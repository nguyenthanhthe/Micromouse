#include "sensor_hub.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "mpu6050.h"
#include "odometry.h"
#include "params.h"
#include "safety_guard.h"
#include "vl53l0x.h"

#define TOF_BASE_ADDR      0x30U
#define TOF_STALE_MS       200U     /* no fresh sample for this long -> treat as "no target" */
/* Back-to-back ranging delivers one sample per timing budget. A sensor is
 * not polled again until shortly before its next sample is due, so the bus
 * carries ~1-3 one-byte status probes per sample instead of a poll every 4 ms. */
#define TOF_PERIOD_US      TOF_TIMING_BUDGET_US
#define TOF_EARLY_US       2000U
#define TOF_I2C_BACKOFF_US 50000U   /* a failing sensor must not stall app_loop on back-to-back I2C timeouts */
#define IMU_FALLBACK_US    4000U    /* poll anyway if MPU_INT never fires */
#define IMU_STALE_US       100000U  /* 100 ms without a gyro sample -> encoders only */
#define IMU_MAX_DT_S       0.02f
/* Zero-velocity update: both wheels still this long and a residual rate
 * below ZUPT_MAX_RADS (2 dps) means the car is parked, not turning. */
#define ZUPT_HOLD_MS       300U
#define ZUPT_MAX_RADS      0.035f
#define VBAT_PERIOD_MS     20U

static vl53l0x_t s_tof[TOF_COUNT];
static uint16_t s_range[TOF_COUNT];
static uint32_t s_range_ms[TOF_COUNT];
static uint32_t s_tof_due_us[TOF_COUNT];
static uint32_t s_tof_samples;
static uint8_t s_tof_mask, s_tof_next;
static tof_sample_fn s_tof_cb;

static bool s_imu_ok, s_stationary = true;
static volatile bool s_imu_int;
static volatile float s_gyro_z;               /* latest yaw rate, for $TEST,IMU */
static float s_accel_g[3];                    /* latest sample, for tilt/pitch/roll */
static uint32_t s_imu_last_us;
static uint32_t s_tilt_since_ms;
static bool s_tilted, s_picked_up;
static int32_t s_zupt_l, s_zupt_r;
static uint32_t s_zupt_ms;

static float s_vbat = VBAT_NOMINAL_V;
static float s_vbat_fast = VBAT_NOMINAL_V;
static bool s_vbat_seeded, s_pack_seen;
static uint32_t s_vbat_ms;
static uint32_t s_tof_poll_us;

static float vbat_read_v(void)
{
    return (float)bsp_adc_vbat() * (3.3f / 4095.0f) * VBAT_DIVIDER + VBAT_DIODE_DROP_V;
}

void bsp_mpu_int_callback(void) { s_imu_int = true; }

static void tof_bringup(void)
{
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, false);
        s_range[i] = VL53L0X_OUT_OF_RANGE;
    }
    bsp_delay_ms(30);   /* Hold shutdown 30ms to fully discharge internal state */
    s_tof_mask = 0;
    /* One at a time: each sensor boots at 0x29 and is moved to 0x30 + i. */
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, true);
        bsp_delay_ms(15);  /* Allow sensor internal oscillator & ROM boot */
        bool ok = false;
        for (uint8_t retry = 0; retry < 3; retry++) {
            if (vl53l0x_init(&s_tof[i], (uint8_t)(TOF_BASE_ADDR + i), TOF_TIMING_BUDGET_US)) {
                ok = true;
                break;
            }
            bsp_delay_ms(10);
        }
        if (ok) {
            s_tof_mask |= (uint8_t)(1U << i);
            s_tof_due_us[i] = bsp_micros();          /* poll from the start */
        } else {
            bsp_xshut_write(i, false);   /* keep a dead sensor off the default address */
        }
    }
}

void sensor_hub_init(void)
{
    tof_bringup();
    s_imu_ok = mpu6050_init();
    odom_use_gyro(s_imu_ok);
    s_imu_last_us = bsp_micros();
    /* ponytail: seed VBAT from live ADC so boot status and USB detection are instant */
    s_vbat = s_vbat_fast = vbat_read_v();
    s_vbat_seeded = true;
    s_pack_seen = s_vbat > 5.0f;
    s_vbat_ms = bsp_millis();
    control_task_set_vbat(s_vbat > 5.0f ? s_vbat : VBAT_NOMINAL_V);
}

void sensor_hub_on_tof_sample(tof_sample_fn fn) { s_tof_cb = fn; }

void sensor_hub_set_stationary(bool stationary)
{
    if (stationary && !s_stationary) {
        mpu6050_bias_restart();
        odom_set_gyro_rate(0.0f);    /* the rate is not refreshed while stationary: a stale one spins the yaw */
    }
    s_stationary = stationary;
    s_picked_up = false;
    s_tilted = false;
}

/* True once neither encoder has moved for ZUPT_HOLD_MS and the gyro reads
 * no real turn. Any wheel tick or a real rate restarts the hold. */
static bool parked(float gyro_rads)
{
    int32_t l, r;
    uint32_t ms = bsp_millis();

    control_task_get_enc_totals(&l, &r);
    if (l != s_zupt_l || r != s_zupt_r || fabsf(gyro_rads) > ZUPT_MAX_RADS) {
        s_zupt_l = l;
        s_zupt_r = r;
        s_zupt_ms = ms;
        return false;
    }
    return ms - s_zupt_ms >= ZUPT_HOLD_MS;
}

static void imu_service(void)
{
    uint32_t now = bsp_micros();
    mpu6050_sample_t m;

    if (!s_imu_ok || (!s_imu_int && now - s_imu_last_us < IMU_FALLBACK_US)) {
        return;
    }
    s_imu_int = false;
    if (!mpu6050_read(&m)) {
        if (now - s_imu_last_us > IMU_STALE_US) {
            odom_use_gyro(false);
        }
        return;
    }
    odom_use_gyro(true);
    s_gyro_z = m.gyro_z_rads;
    s_accel_g[0] = m.accel_g[0];
    s_accel_g[1] = m.accel_g[1];
    s_accel_g[2] = m.accel_g[2];
    float dt = (float)(now - s_imu_last_us) * 1e-6f;
    s_imu_last_us = now;

    if (s_stationary) {
        mpu6050_bias_feed();
    } else if (parked(m.gyro_z_rads)) {
        /* Parked in MANUAL/RUN: hold yaw and keep tracking the bias as it
         * drifts with temperature (the window spread check still rejects motion). */
        mpu6050_bias_feed();
        odom_set_gyro_rate(0.0f);
    } else if (dt < IMU_MAX_DT_S) {
        odom_set_gyro_rate(m.gyro_z_rads * params()->gyro_scale);
    }

#if defined(PICKUP_TILT_G)
    if (PICKUP_TILT_G > 0.0f) {
        bool tilted = fabsf(m.accel_g[0]) > PICKUP_TILT_G || fabsf(m.accel_g[1]) > PICKUP_TILT_G;
        uint32_t ms = bsp_millis();
        if (!tilted) {
            s_tilted = false;
        } else if (!s_tilted) {
            s_tilted = true;
            s_tilt_since_ms = ms;
        } else if (ms - s_tilt_since_ms >= PICKUP_TILT_MS) {
            s_picked_up = true;
        }
    }
#endif
}

static void tof_service(void)
{
    uint32_t now_us = bsp_micros();
    uint32_t now_ms = bsp_millis();
    uint16_t mm;

    if (now_us - s_tof_poll_us < 1000U) {      /* at most one sensor poll per millisecond */
        return;
    }
    s_tof_poll_us = now_us;

    /* Round robin over the sensors whose sample is (nearly) due. */
    for (uint8_t k = 0; k < TOF_COUNT; k++) {
        uint8_t i = (uint8_t)((s_tof_next + k) % TOF_COUNT);

        if (!(s_tof_mask & (1U << i)) || (int32_t)(now_us - s_tof_due_us[i]) < 0) {
            continue;
        }
        s_tof_next = (uint8_t)((i + 1U) % TOF_COUNT);
        /* poll() is also false for "sample not ready": only a real bus error,
         * seen as a new I2C error count, may back the sensor off. */
        uint32_t i2c_errors = bsp_i2c_error_count();
        if (vl53l0x_poll(&s_tof[i], &mm)) {
            if (mm < TOF_HORIZ_SCALE_MAX_MM) {
                mm = (uint16_t)((float)mm * TOF_HORIZ_SCALE + 0.5f);
            }
            s_range[i] = mm;
            s_range_ms[i] = now_ms;
            s_tof_due_us[i] = now_us + TOF_PERIOD_US - TOF_EARLY_US;
            s_tof_samples++;
            if (s_tof_cb) {
                s_tof_cb(i, mm);
            }
        } else {
            if (bsp_i2c_error_count() != i2c_errors) {
                s_tof_due_us[i] = now_us + TOF_I2C_BACKOFF_US;
            }
            if (now_ms - s_range_ms[i] > TOF_STALE_MS) {
                s_range[i] = VL53L0X_OUT_OF_RANGE;
            }
        }
        break;
    }
    /* Every millisecond, as before: TOF_HALT_SAMPLES counts these calls. */
    safety_guard_tof_update(s_range, TOF_COUNT);
}

static void vbat_service(void)
{
    uint32_t now = bsp_millis();

    if (now - s_vbat_ms < VBAT_PERIOD_MS) {
        return;
    }
    s_vbat_ms = now;
    float v = vbat_read_v();
    if (!s_vbat_seeded) {
        s_vbat = s_vbat_fast = v;
        s_vbat_seeded = true;
    } else {
        /* Argon: 95/5 EMA smooths 20kHz PWM noise; fast 35% EMA (~57 ms tau) catches brownouts */
        s_vbat += 0.05f * (v - s_vbat);
        s_vbat_fast += 0.35f * (v - s_vbat_fast);
    }
    if (s_vbat > 5.0f) {
        s_pack_seen = true;
    }
    /* On USB power alone the divider reads ~0 V: keep the loop gains sane. */
    control_task_set_vbat(s_vbat > 5.0f ? s_vbat : VBAT_NOMINAL_V);
}

void sensor_hub_poll(void)
{
    imu_service();
    tof_service();
    vbat_service();
}

bool sensor_hub_imu_ok(void) { return s_imu_ok; }
bool sensor_hub_gyro_ready(void) { return !s_imu_ok || mpu6050_bias_ready(); }
float sensor_hub_gyro_z(void) { return s_gyro_z; }
uint8_t sensor_hub_tof_present_mask(void) { return s_tof_mask; }
uint32_t sensor_hub_tof_samples(void) { return s_tof_samples; }
const uint16_t *sensor_hub_tof_ranges(void) { return s_range; }
float sensor_hub_vbat(void) { return s_vbat; }
float sensor_hub_vbat_fast(void) { return s_vbat_fast; }
bool sensor_hub_pack_present(void) { return s_pack_seen; }
bool sensor_hub_picked_up(void) { return s_picked_up; }

/* Tilt from the gravity vector: x forward, y left, z up (robot frame).
 * Stale > 100 ms or a missing IMU reports false and keeps the last angles. */
bool sensor_hub_tilt_deg(float *pitch_deg, float *roll_deg)
{
    if (!s_imu_ok || bsp_micros() - s_imu_last_us > IMU_STALE_US) {
        return false;
    }
    float az = s_accel_g[2];
    if (fabsf(az) < 0.05f) {
        az = (az >= 0.0f) ? 0.05f : -0.05f;    /* atan2 domain guard, 87+ deg tilt */
    }
    *pitch_deg = atan2f(s_accel_g[0], fabsf(az)) * 57.29578f;
    *roll_deg = atan2f(s_accel_g[1], fabsf(az)) * 57.29578f;
    return true;
}
