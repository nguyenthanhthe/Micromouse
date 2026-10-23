#include "motor_pid.h"

#include <math.h>

#include "params.h"
#include "robot_config.h"

void motor_pid_reset(motor_pid_t *pid)
{
    pid->integral = 0.0f;
    pid->last_duty = 0.0f;
    pid->last_target = 0.0f;
}

float motor_pid_step(motor_pid_t *pid, float target, float measured, float vbat, float dt)
{
    /* NaN/Inf must never reach the PWM register: every comparison against
     * NaN is false, so it would pass straight through the clamps below. */
    if (!(target == target) || !(measured == measured) || !(vbat == vbat) || !(dt == dt) ||
        target > 1.0e6f || target < -1.0e6f || measured > 1.0e6f || measured < -1.0e6f) {
        pid->integral = 0.0f;
        pid->last_duty = 0.0f;
        return 0.0f;
    }

    /* Deadband reset: when commanded to stand still, reset integral to prevent windup */
    if (fabsf(target) < 0.5f) {
        pid->integral = 0.0f;
        pid->last_duty = 0.0f;
        pid->last_target = 0.0f;
        return 0.0f;
    }

    /* Direction reversal: the stored integral belongs to the old direction and
     * must not fight the new command (guard back-off right after a stall). */
    if (pid->last_target != 0.0f && ((pid->last_target > 0.0f) != (target > 0.0f))) {
        pid->integral = 0.0f;
    }
    pid->last_target = target;

    /* Gains are tunable over the link; read them as one consistent snapshot so
     * a $SET landing mid-step cannot mix a new KI with an old KP. */
    params_t ps;
    params_snapshot(&ps);
    float kv = ps.pid_kv, ks = ps.pid_ks, kp = ps.pid_kp, ki = ps.pid_ki, slew = ps.slew_duty;

    float err = target - measured;
    float ff = kv * target;

    if (target > 0.5f) {
        ff += ks;
    } else if (target < -0.5f) {
        ff -= ks;
    }

    /* Clamp the battery first, so the limit and the duty divisor agree. */
    if (vbat < 3.0f) {
        vbat = 3.0f;
    }
    float limit = vbat < PID_MAX_VOLTS ? vbat : PID_MAX_VOLTS;

    /* Back-calculation anti-windup: bound the integral by the headroom that is
     * left after feed-forward and P, not by the raw actuator limit. */
    float base = ff + kp * err;
    float head = limit - fabsf(base);
    float i_max = (head > 0.0f) ? head : 0.0f;

    float volts = base + pid->integral;
    if (volts > limit) {
        volts = limit;
    } else if (volts < -limit) {
        volts = -limit;
    }

    /* Integrate only when the error does not push the output further into
     * saturation; the clamp keeps the stored windup inside the headroom. */
    float i_next = pid->integral + ki * err * dt;
    if (i_next > i_max) {
        i_next = i_max;
    } else if (i_next < -i_max) {
        i_next = -i_max;
    }
    if (!((volts >= limit && err > 0.0f) || (volts <= -limit && err < 0.0f))) {
        pid->integral = i_next;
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
