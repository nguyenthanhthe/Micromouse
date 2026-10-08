/* 1 kHz real-time task: encoders, odometry, safety guard, wheel speed loops. */
#ifndef CONTROL_TASK_H
#define CONTROL_TASK_H

typedef enum {
    CONTROL_COAST = 0,     /* outputs off, robot rolls freely */
    CONTROL_BRAKE,         /* windings shorted */
    CONTROL_VELOCITY,      /* closed-loop wheel speeds, safety guard may override */
} control_mode_t;

void control_task_init(void);
void control_task_set_mode(control_mode_t mode);
void control_task_set_twist(float v_cms, float omega_rads);
void control_task_set_vbat(float volts);
void control_task_get_wheel_speeds(float *left_cms, float *right_cms);

#endif
