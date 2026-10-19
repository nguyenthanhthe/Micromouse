#include "sensor_hub.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "mpu6050.h"
#include "odometry.h"
#include "safety_guard.h"
#include "vl53l0x.h"

#define TOF_BASE_ADDR      0x30U
#define TOF_STALE_MS       200U     /* no fresh sample for this long -> treat as "no target" */
#define IMU_FALLBACK_US    4000U    /* poll anyway if MPU_INT never fires */
#define IMU_MAX_DT_S       0.02f
#define VBAT_PERIOD_MS     20U

static vl53l0x_t s_tof[TOF_COUNT];
static uint16_t s_range[TOF_COUNT];
static uint32_t s_range_ms[TOF_COUNT];
static uint8_t s_tof_mask, s_tof_next;
static tof_sample_fn s_tof_cb;

static bool s_imu_ok, s_stationary = true;
static volatile bool s_imu_int;
static uint32_t s_imu_last_us;
static uint32_t s_tilt_since_ms;
static bool s_tilted, s_picked_up;

static float s_vbat = VBAT_NOMINAL_V;
static uint32_t s_vbat_ms;
static uint32_t s_tof_poll_us;

void bsp_mpu_int_callback(void) { s_imu_int = true; }

static void tof_bringup(void)
{
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, false);
        s_range[i] = VL53L0X_OUT_OF_RANGE;
    }
    bsp_delay_ms(10);
    s_tof_mask = 0;
    /* One at a time: each sensor boots at 0x29 and is moved to 0x30 + i. */
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, true);
        bsp_delay_ms(5);
        if (vl53l0x_init(&s_tof[i], (uint8_t)(TOF_BASE_ADDR + i), TOF_TIMING_BUDGET_US)) {
            s_tof_mask |= (uint8_t)(1U << i);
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
}

void sensor_hub_on_tof_sample(tof_sample_fn fn) { s_tof_cb = fn; }

void sensor_hub_set_stationary(bool stationary)
{
    if (stationary && !s_stationary) {
        mpu6050_bias_restart();
    }
    s_stationary = stationary;
    s_picked_up = false;
    s_tilted = false;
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
        return;
    }
    float dt = (float)(now - s_imu_last_us) * 1e-6f;
    s_imu_last_us = now;

    if (s_stationary) {
        mpu6050_bias_feed();
    } else if (dt < IMU_MAX_DT_S) {
        odom_set_gyro_rate(m.gyro_z_rads);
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

    if (now_us - s_tof_poll_us < 1000U) {      /* one status poll per millisecond */
        return;
    }
    s_tof_poll_us = now_us;

    uint8_t i = s_tof_next;
    s_tof_next = (uint8_t)((s_tof_next + 1U) % TOF_COUNT);

    if (!(s_tof_mask & (1U << i))) {
        return;
    }
    if (vl53l0x_poll(&s_tof[i], &mm)) {
        s_range[i] = mm;
        s_range_ms[i] = now_ms;
        if (s_tof_cb) {
            s_tof_cb(i, mm);
        }
    } else if (now_ms - s_range_ms[i] > TOF_STALE_MS) {
        s_range[i] = VL53L0X_OUT_OF_RANGE;
    }
    safety_guard_tof_update(s_range, TOF_COUNT);
}

static void vbat_service(void)
{
    uint32_t now = bsp_millis();

    if (now - s_vbat_ms < VBAT_PERIOD_MS) {
        return;
    }
    s_vbat_ms = now;
    float v = (float)bsp_adc_vbat() * (3.3f / 4095.0f) * VBAT_DIVIDER + VBAT_DIODE_DROP_V;
    /* Argon: 95/5 EMA filter smooths out 20kHz PWM switching noise without hardware capacitor */
    s_vbat += 0.05f * (v - s_vbat);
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
uint8_t sensor_hub_tof_present_mask(void) { return s_tof_mask; }
const uint16_t *sensor_hub_tof_ranges(void) { return s_range; }
float sensor_hub_vbat(void) { return s_vbat; }
bool sensor_hub_picked_up(void) { return s_picked_up; }
