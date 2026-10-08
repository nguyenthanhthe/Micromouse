/* Dead reckoning: distance from the wheel encoders, heading from the gyro
 * (encoder heading is the fallback when the IMU is missing).
 * World frame: cm, origin at the arena's bottom-left corner, heading CCW from +X.
 */
#ifndef ODOMETRY_H
#define ODOMETRY_H

#include <stdbool.h>

typedef struct {
    float x, y, th;
} pose_t;

void odom_reset(const pose_t *pose);
void odom_use_gyro(bool on);
void odom_update_wheels(float d_left_cm, float d_right_cm);   /* 1 kHz ISR */
void odom_add_gyro(float d_theta_rad);                        /* main loop */
void odom_get(pose_t *out);

float wrap_pi(float a);

#endif
