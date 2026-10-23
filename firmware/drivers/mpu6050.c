#include "mpu6050.h"

#include "bsp.h"
#include "robot_config.h"

#define MPU_ADDR          0x68U
#define REG_SMPLRT_DIV    0x19U
#define REG_CONFIG        0x1AU
#define REG_GYRO_CONFIG   0x1BU
#define REG_ACCEL_CONFIG  0x1CU
#define REG_INT_PIN_CFG   0x37U
#define REG_INT_ENABLE    0x38U
#define REG_ACCEL_XOUT_H  0x3BU
#define REG_PWR_MGMT_1    0x6BU
#define REG_WHO_AM_I      0x75U

#define GYRO_LSB_PER_DPS  65.5f      /* +-500 dps */
#define ACCEL_LSB_PER_G   8192.0f    /* +-4 g */
#define DEG_TO_RAD        0.0174532925f

#define BIAS_WINDOW       250        /* samples: 0.5 s at 500 Hz */
#define BIAS_MAX_SPREAD   131        /* raw LSB: 2 dps peak-to-peak inside a window */
#define BIAS_READY_WINDOWS 4

static volatile int16_t s_last_raw_z;
static volatile float s_bias_raw;             /* running mean of accepted windows */
static uint16_t s_windows;
static uint32_t s_bias_samples;               /* samples fed to the estimator */
static int32_t s_win_sum;
static int16_t s_win_min, s_win_max;
static uint16_t s_win_n;

static bool wr(uint8_t reg, uint8_t val) { return bsp_i2c_write(MPU_ADDR, reg, &val, 1); }

bool mpu6050_init(void)
{
    uint8_t id = 0;

    if (!bsp_i2c_read(MPU_ADDR, REG_WHO_AM_I, &id, 1)) {
        return false;
    }
    /* 0x68 is the genuine part; clones answer with other IDs but behave the same. */
    (void)id;
    if (!wr(REG_PWR_MGMT_1, 0x80U)) {       /* device reset */
        return false;
    }
    bsp_delay_ms(100);
    bool ok = wr(REG_PWR_MGMT_1, 0x01U);    /* wake, clock from gyro X PLL */
    bsp_delay_ms(10);
    ok = ok && wr(REG_CONFIG, 0x03U);       /* DLPF 42 Hz, 1 kHz internal rate */
    ok = ok && wr(REG_SMPLRT_DIV, 0x01U);   /* 500 Hz */
    ok = ok && wr(REG_GYRO_CONFIG, 0x08U);  /* +-500 dps */
    ok = ok && wr(REG_ACCEL_CONFIG, 0x08U); /* +-4 g */
    ok = ok && wr(REG_INT_PIN_CFG, 0x10U);  /* active-high pulse, cleared by any read */
    ok = ok && wr(REG_INT_ENABLE, 0x01U);   /* data ready */
    mpu6050_bias_restart();
    return ok;
}

bool mpu6050_read(mpu6050_sample_t *out)
{
    uint8_t b[14];

    if (!bsp_i2c_read(MPU_ADDR, REG_ACCEL_XOUT_H, b, sizeof b)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        out->accel_g[i] = (float)(int16_t)((b[2 * i] << 8) | b[2 * i + 1]) / ACCEL_LSB_PER_G;
    }
    s_last_raw_z = (int16_t)((b[12] << 8) | b[13]);
    out->gyro_z_rads = (float)IMU_GYRO_Z_SIGN * ((float)s_last_raw_z - s_bias_raw) / GYRO_LSB_PER_DPS * DEG_TO_RAD;
    return true;
}

static void window_restart(void)
{
    s_win_sum = 0;
    s_win_n = 0;
    s_win_min = INT16_MAX;
    s_win_max = INT16_MIN;
}

void mpu6050_bias_restart(void)
{
    s_windows = 0;
    s_bias_samples = 0;
    window_restart();
}

void mpu6050_bias_feed(void)
{
    s_bias_samples++;
    s_win_sum += s_last_raw_z;
    if (s_last_raw_z < s_win_min) {
        s_win_min = s_last_raw_z;
    }
    if (s_last_raw_z > s_win_max) {
        s_win_max = s_last_raw_z;
    }
    if (++s_win_n < BIAS_WINDOW) {
        return;
    }
    if ((int32_t)s_win_max - (int32_t)s_win_min <= BIAS_MAX_SPREAD) {
        float mean = (float)s_win_sum / (float)BIAS_WINDOW;
        /* Plain average at first, then a slow tracker (window = 16). */
        uint16_t n = s_windows < 16U ? s_windows : 15U;
        s_bias_raw = (s_bias_raw * (float)n + mean) / (float)(n + 1U);
        if (s_windows < UINT16_MAX) {
            s_windows++;
        }
    }
    window_restart();
}

bool mpu6050_bias_ready(void) { return s_windows >= BIAS_READY_WINDOWS; }
float mpu6050_bias_dps(void) { return s_bias_raw / GYRO_LSB_PER_DPS; }
uint16_t mpu6050_bias_samples(void) { return (uint16_t)(s_bias_samples > 0xFFFFU ? 0xFFFFU : s_bias_samples); }
