/* Independent wheel speed loops: feed-forward + PID, output as PWM duty. */
#ifndef MOTOR_PID_H
#define MOTOR_PID_H

typedef struct {
    float integral;       /* volts */
    float last_duty;      /* for slew-rate limiting (voltage surge protection) */
    float last_target;    /* sign of the last active target: reversal detection */
    float last_measured;  /* previous wheel speed: D-term on measurement */
} motor_pid_t;

void  motor_pid_reset(motor_pid_t *pid);
/* target/measured in cm/s; returns duty in -1..+1 for the given battery voltage. */
float motor_pid_step(motor_pid_t *pid, float target, float measured, float vbat, float dt);

#endif
