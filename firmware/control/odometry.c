#include "odometry.h"

#include <math.h>

#include "bsp.h"
#include "robot_config.h"

static volatile pose_t s_pose;
static volatile bool s_use_gyro;

float wrap_pi(float a)
{
    while (a > 3.14159265f) {
        a -= 6.2831853f;
    }
    while (a < -3.14159265f) {
        a += 6.2831853f;
    }
    return a;
}

void odom_reset(const pose_t *pose)
{
    __disable_irq();
    s_pose = *pose;
    __enable_irq();
}

void odom_use_gyro(bool on) { s_use_gyro = on; }

void odom_update_wheels(float d_left_cm, float d_right_cm)
{
    float ds = 0.5f * (d_left_cm + d_right_cm);
    float th = s_pose.th;

    if (!s_use_gyro) {
        float dth = (d_right_cm - d_left_cm) / WHEEL_TRACK_CM;
        s_pose.th = wrap_pi(th + dth);
        th += 0.5f * dth;
    }
    s_pose.x += ds * cosf(th);
    s_pose.y += ds * sinf(th);
}

void odom_add_gyro(float d_theta_rad)
{
    if (!s_use_gyro) {
        return;
    }
    __disable_irq();
    s_pose.th = wrap_pi(s_pose.th + d_theta_rad);
    __enable_irq();
}

void odom_get(pose_t *out)
{
    __disable_irq();
    *out = s_pose;
    __enable_irq();
}
