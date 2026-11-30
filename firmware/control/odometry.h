/* Dead reckoning: distance from the wheel encoders, heading from the gyro
 * (encoder heading is the fallback when the IMU is missing).
 * Frame: cm, heading CCW from +X. The origin is wherever odom_reset() put it -
 * for a run that is the car's own position when it starts (see golden_path.h).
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
void odom_set_gyro_rate(float gyro_z_rads);                   /* feed latest yaw rate for slip check */
float odom_gyro_rate(void);                                   /* latest yaw rate, rad/s (ISR-safe) */
bool  odom_gyro_active(void);                                 /* true when IMU yaw is enabled */
void odom_get(pose_t *out);
void odom_shift_lat(float d_lat_cm);   /* wall re-localization: nudge along the car's left axis */
void odom_shift_fwd(float d_fwd_cm);   /* front ToF re-localization: nudge along the car's heading */

float wrap_pi(float a);

#endif
