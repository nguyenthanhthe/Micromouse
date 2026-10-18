#include "motor_pid.h"

#include <math.h>

#include "robot_config.h"

void motor_pid_reset(motor_pid_t *pid) { pid->integral = 0.0f; }

float motor_pid_step(motor_pid_t *pid, float target, float measured, float vbat, float dt)
{
    /* Deadband reset: when commanded to stand still, reset integral to prevent windup */
    if (fabsf(target) < 0.5f) {
        pid->integral = 0.0f;
        return 0.0f;
    }

    float err = target - measured;
    float ff = PID_KV_V_PER_CMS * target;

    if (target > 0.5f) {
        ff += PID_KS_V;
    } else if (target < -0.5f) {
        ff -= PID_KS_V;
    }

    float volts = ff + PID_KP_V_PER_CMS * err + pid->integral;
    float limit = vbat < PID_MAX_VOLTS ? vbat : PID_MAX_VOLTS;

    /* Anti-windup: integrate only while the output is not saturated, or when
     * the error would pull it back out of saturation. */
    if ((volts < limit && volts > -limit) || (volts >= limit && err < 0.0f) || (volts <= -limit && err > 0.0f)) {
        pid->integral += PID_KI_V_PER_CM * err * dt;
    }
    if (volts > limit) {
        volts = limit;
    } else if (volts < -limit) {
        volts = -limit;
    }
    if (vbat < 3.0f) {
        vbat = 3.0f;
    }
    return volts / vbat;
}
