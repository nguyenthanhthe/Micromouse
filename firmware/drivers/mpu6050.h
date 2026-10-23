/* MPU-6050 at 0x68: yaw rate for heading, accelerometer for pickup detection. */
#ifndef MPU6050_H
#define MPU6050_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float gyro_z_rads;      /* bias-corrected, sign per IMU_GYRO_Z_SIGN */
    float accel_g[3];
} mpu6050_sample_t;

bool mpu6050_init(void);                    /* 500 Hz output, +-500 dps, +-4 g */
bool mpu6050_read(mpu6050_sample_t *out);

/* Gyro bias: feed every sample while the robot is at rest. Samples are
 * grouped into half-second windows; a window is kept only if the robot was
 * still. The estimate only ever uses completed windows, so the jolt of a
 * finger on the start button cannot corrupt it. */
void  mpu6050_bias_restart(void);
void  mpu6050_bias_feed(void);              /* uses the last sample read */
bool  mpu6050_bias_ready(void);             /* at least 2 s of quiet data */
float mpu6050_bias_dps(void);
uint16_t mpu6050_bias_samples(void);        /* samples fed since the last restart */

#endif
