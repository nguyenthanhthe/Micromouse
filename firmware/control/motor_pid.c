#include "motor_pid.h"

#include <math.h>

#include "params.h"
#include "robot_config.h"

void motor_pid_reset(motor_pid_t *pid)
{
    pid->integral = 0.0f;
    pid->last_duty = 0.0f;
}

float motor_pid_step(motor_pid_t *pid, float target, float measured, float vbat, float dt)
{
    /* Deadband reset: when commanded to stand still, reset integral to prevent windup */
    if (fabsf(target) < 0.5f) {
        pid->integral = 0.0f;
        pid->last_duty = 0.0f;
        return 0.0f;
    }

    /* Gains are tunable over the link; read each once so one step uses a
     * consistent set even if $SET lands mid-step. */
    const params_t *p = params();
    float kv = p->pid_kv, ks = p->pid_ks, kp = p->pid_kp, ki = p->pid_ki, slew = p->slew_duty;

    float err = target - measured;
    float ff = kv * target;

    if (target > 0.5f) {
        ff += ks;
    } else if (target < -0.5f) {
        ff -= ks;
    }

    float volts = ff + kp * err + pid->integral;
    float limit = vbat < PID_MAX_VOLTS ? vbat : PID_MAX_VOLTS;

    /* Anti-windup: integrate only while the output is not saturated, or when
     * the error would pull it back out of saturation. */
    if ((volts < limit && volts > -limit) || (volts >= limit && err < 0.0f) || (volts <= -limit && err > 0.0f)) {
        pid->integral += ki * err * dt;
        if (pid->integral > limit) {
            pid->integral = limit;
        } else if (pid->integral < -limit) {
            pid->integral = -limit;
        }
    }
    if (volts > limit) {
        volts = limit;
    } else if (volts < -limit) {
        volts = -limit;
    }
    if (vbat < 3.0f) {
        vbat = 3.0f;
    }

    float target_duty = volts / vbat;
    /* Slew-rate limiter: prevents instant -100% to +100% inductive spikes on DRV8833 VM */
    float delta = target_duty - pid->last_duty;
    if (delta > slew) {
        target_duty = pid->last_duty + slew;
    } else if (delta < -slew) {
        target_duty = pid->last_duty - slew;
    }
    pid->last_duty = target_duty;
    return target_duty;
}
