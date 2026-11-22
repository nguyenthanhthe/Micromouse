/* 1 kHz real-time task: encoders, odometry, safety guard, wheel speed loops. */
#ifndef CONTROL_TASK_H
#define CONTROL_TASK_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CONTROL_COAST = 0,     /* outputs off, robot rolls freely */
    CONTROL_BRAKE,         /* windings shorted */
    CONTROL_VELOCITY,      /* closed-loop wheel speeds, safety guard may override */
} control_mode_t;

/* Execution time of the 1 kHz tick, measured with the DWT cycle counter. */
typedef struct {
    uint32_t last_us;
    uint32_t max_us;       /* worst tick in the current window */
    uint32_t avg_us;       /* mean tick in the current window */
    uint32_t over_budget;  /* ticks longer than LOOP_BUDGET_US, since boot */
    uint32_t overruns;     /* ticks still running when the next was due, since boot */
    uint32_t ticks;
} control_stats_t;

void control_task_init(void);
void control_task_set_mode(control_mode_t mode);
void control_task_set_twist(float v_cms, float omega_rads);
void control_task_set_vbat(float volts);
void control_task_test_motor(float duty_l, float duty_r);   /* bench: raw open-loop PWM */
void control_task_get_wheel_speeds(float *left_cms, float *right_cms);   /* measured */
void control_task_get_targets(float *left_cms, float *right_cms);        /* commanded */
void control_task_get_enc_totals(int32_t *left, int32_t *right);         /* counts since boot */
void control_task_stats(control_stats_t *out, bool reset_window);

#endif
