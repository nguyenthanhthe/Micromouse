#include "odometry.h"

#include <math.h>

#include "bsp.h"
#include "robot_config.h"

static volatile pose_t s_pose;
static volatile bool s_use_gyro;
static volatile float s_gyro_w;       /* rad/s, latest measured yaw rate */

#define SLIP_RATE_RADS 1.5f           /* rad/s mismatch threshold (~85 deg/s) */

float wrap_pi(float a)
{
    /* Bounded by construction (Rule 4): the loop can never hang the 1 kHz ISR. */
    if (!(a == a)) {
        return 0.0f;                 /* NaN in, zero out: never propagate */
    }
    for (uint8_t i = 0; i < 4U; i++) {
        if (a > 3.14159265f) {
            a -= 6.2831853f;
        } else if (a < -3.14159265f) {
            a += 6.2831853f;
        } else {
            break;
        }
    }
    if (a > 3.14159265f || a < -3.14159265f) {
        return 0.0f;                 /* still out of range (Inf): refuse it */
    }
    return a;
}

void odom_reset(const pose_t *pose)
{
    uint32_t pm = bsp_irq_save();
    s_pose = *pose;
    s_gyro_w = 0.0f;
    bsp_irq_restore(pm);
}

void odom_use_gyro(bool on)
{
    s_use_gyro = on;
    if (!on) {
        s_gyro_w = 0.0f;
    }
}

void odom_update_wheels(float d_left_cm, float d_right_cm)
{
    float ds = 0.5f * (d_left_cm + d_right_cm);
    float th = s_pose.th;

    if (!s_use_gyro) {
        float dth = (d_right_cm - d_left_cm) / WHEEL_TRACK_CM;
        s_pose.th = wrap_pi(th + dth);
        th += 0.5f * dth; /* midpoint angle */
    } else {
        /* Midpoint angle integration with slip detection:
         * At 1 kHz, dt is 0.001 s. Compare encoder rotation rate with gyro rate. */
        float w = s_gyro_w;
        float dth_enc = (d_right_cm - d_left_cm) / WHEEL_TRACK_CM;
        float w_enc = dth_enc * 1000.0f;
        float dth;
        if (fabsf(w_enc - w) > SLIP_RATE_RADS) {
            /* Wheel slip detected: reject encoder yaw, integrate purely with gyro */
            dth = w * 0.001f;
        } else {
            /* Consistent: blend gyro and wheel midpoint */
            dth = 0.85f * w * 0.001f + 0.15f * dth_enc;
        }
        s_pose.th = wrap_pi(th + dth);
        th += 0.5f * dth; /* midpoint angle */
    }
    s_pose.x += ds * cosf(th);
    s_pose.y += ds * sinf(th);
}

void odom_add_gyro(float d_theta_rad)
{
    if (!s_use_gyro) {
        return;
    }
    uint32_t pm = bsp_irq_save();
    s_pose.th = wrap_pi(s_pose.th + d_theta_rad);
    bsp_irq_restore(pm);
}

void odom_set_gyro_rate(float gyro_z_rads)
{
    s_gyro_w = gyro_z_rads;
}

float odom_gyro_rate(void)
{
    return s_gyro_w;
}

bool odom_gyro_active(void)
{
    return s_use_gyro;
}

void odom_get(pose_t *out)
{
    uint32_t pm = bsp_irq_save();
    *out = s_pose;
    bsp_irq_restore(pm);
}

/* Wall re-localization: shift the pose estimate by d_lat_cm along the car's
 * left axis (+ = left). Persistent: every later odom_get() sees it. */
void odom_shift_lat(float d_lat_cm)
{
    uint32_t pm = bsp_irq_save();
    float c = cosf(s_pose.th), s = sinf(s_pose.th);
    s_pose.x -= d_lat_cm * s;
    s_pose.y += d_lat_cm * c;
    bsp_irq_restore(pm);
}

void odom_shift_fwd(float d_fwd_cm)
{
    uint32_t pm = bsp_irq_save();
    s_pose.x += d_fwd_cm * cosf(s_pose.th);
    s_pose.y += d_fwd_cm * sinf(s_pose.th);
    bsp_irq_restore(pm);
}
