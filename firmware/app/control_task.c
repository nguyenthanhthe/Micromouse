#include "control_task.h"

#include <math.h>

#include "bsp.h"
#include "drv8833.h"
#include "motor_pid.h"
#include "odometry.h"
#include "params.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "itr1502.h"

#define SPEED_LOOP_DIV 5                 /* 1 kHz / 5 = 200 Hz */
#define SPEED_LOOP_DT  (0.001f * SPEED_LOOP_DIV)
#define SPEED_LPF      0.5f
#define YAW_DAMP_MAX_RADS 2.5f           /* cap gyro rate correction against IMU spikes */

static volatile control_mode_t s_mode;
static volatile float s_target_l, s_target_r;
static volatile float s_target_v, s_target_w;
static volatile float s_speed_l, s_speed_r;
static volatile float s_vbat = VBAT_NOMINAL_V;
static motor_pid_t s_pid_l, s_pid_r;
static int32_t s_acc_l, s_acc_r;
static uint8_t s_div;
static bool s_pid_running;
static uint32_t s_last_speed_us;

/* Bench motor test: raw open-loop duty, overriding the mode until
 * control_task_set_mode() is called again (the $TEST dead-man does that). */
static volatile bool s_raw;
static volatile float s_raw_l, s_raw_r;

/* Encoder totals since boot, for the $TEST,ENC polarity check. */
static volatile int32_t s_enc_total_l, s_enc_total_r;

/* Loop-budget accounting, written by the tick ISR only. */
static uint32_t s_budget_cyc;
static volatile uint32_t s_win_sum, s_win_n, s_win_max;
static volatile uint32_t s_last_cyc, s_over_budget, s_overruns, s_ticks;

void control_task_init(void)
{
    s_mode = CONTROL_COAST;
    s_target_l = s_target_r = 0.0f;
    s_target_v = s_target_w = 0.0f;
    motor_pid_reset(&s_pid_l);
    motor_pid_reset(&s_pid_r);
    s_budget_cyc = LOOP_BUDGET_US * bsp_cycles_per_us();
    s_last_speed_us = bsp_micros();
    bsp_control_tick_start();
}

void control_task_set_mode(control_mode_t mode)
{
    uint32_t pm = bsp_irq_save();
    s_raw = false;               /* leaving whatever ran before ends the raw test */
    s_mode = mode;
    bsp_irq_restore(pm);
}

void control_task_test_motor(float duty_l, float duty_r)
{
    uint32_t pm = bsp_irq_save();
    s_raw_l = duty_l;
    s_raw_r = duty_r;
    s_raw = true;
    s_mode = CONTROL_VELOCITY;   /* anything but coast/brake; raw overrides below */
    bsp_irq_restore(pm);
}

void control_task_get_enc_totals(int32_t *left, int32_t *right)
{
    uint32_t pm = bsp_irq_save();
    *left = s_enc_total_l;
    *right = s_enc_total_r;
    bsp_irq_restore(pm);
}

void control_task_set_twist(float v_cms, float omega_rads)
{
    float half = 0.5f * WHEEL_TRACK_CM * omega_rads;

    uint32_t pm = bsp_irq_save();
    s_target_v = v_cms;
    s_target_w = omega_rads;
    s_target_l = v_cms - half;
    s_target_r = v_cms + half;
    bsp_irq_restore(pm);
}

void control_task_set_vbat(float volts) { s_vbat = volts < 3.0f ? 3.0f : volts; }

/* Both wheels from the same tick: the ISR updates them as a pair. */
void control_task_get_wheel_speeds(float *left_cms, float *right_cms)
{
    uint32_t pm = bsp_irq_save();
    *left_cms = s_speed_l;
    *right_cms = s_speed_r;
    bsp_irq_restore(pm);
}

void control_task_get_targets(float *left_cms, float *right_cms)
{
    uint32_t pm = bsp_irq_save();
    *left_cms = s_target_l;
    *right_cms = s_target_r;
    bsp_irq_restore(pm);
}

void control_task_stats(control_stats_t *out, bool reset_window)
{
    uint32_t pm = bsp_irq_save();
    uint32_t cpu = bsp_cycles_per_us();
    out->last_us = s_last_cyc / cpu;
    out->max_us = s_win_max / cpu;
    out->avg_us = s_win_n ? (s_win_sum / s_win_n) / cpu : 0U;
    out->over_budget = s_over_budget;
    out->overruns = s_overruns;
    out->ticks = s_ticks;
    if (reset_window) {
        s_win_sum = s_win_n = s_win_max = 0;
    }
    bsp_irq_restore(pm);
}

static void pid_stop(void)
{
    if (s_pid_running) {
        motor_pid_reset(&s_pid_l);
        motor_pid_reset(&s_pid_r);
        s_pid_running = false;
    }
}

static void control_tick(void)
{
    int32_t dl = ENC_RIGHT_SIGN * (int32_t)bsp_encoder_right_delta();   /* channels crossed, see robot_config.h */
    int32_t dr = ENC_LEFT_SIGN * (int32_t)bsp_encoder_left_delta();

    odom_update_wheels((float)dl * CM_PER_COUNT, (float)dr * CM_PER_COUNT);
    s_acc_l += dl;
    s_acc_r += dr;
    s_enc_total_l += dl;
    s_enc_total_r += dr;

    safety_guard_tick_1khz(itr1502_on_tape(LINE_LEFT), itr1502_on_tape(LINE_RIGHT));

    control_mode_t mode = s_mode;
    if (mode == CONTROL_VELOCITY && safety_guard_brake_pending()) {
        drv8833_brake();                 /* hold the reflex brake between speed-loop runs */
    }

    /* Bench motor test: raw duty at the full 1 kHz rate, reflex brake still
     * wins. The speed loop stays off, so no PID state is disturbed. */
    if (s_raw) {
        if (safety_guard_brake_pending()) {
            drv8833_brake();
        } else {
            drv8833_set(s_raw_l, s_raw_r);
        }
        return;
    }

    if (++s_div < SPEED_LOOP_DIV) {
        return;
    }
    s_div = 0;

    /* Measure the real interval: the ISR can skip ticks, and dividing the
     * accumulated counts by a fixed 5 ms over-reports the speed. */
    uint32_t now_us = bsp_micros();
    float dt = (float)(now_us - s_last_speed_us) * 1e-6f;
    s_last_speed_us = now_us;
    if (dt < 0.0005f) {
        dt = SPEED_LOOP_DT;
    } else if (dt > 0.050f) {
        dt = 0.050f;
    }

    float vl = (float)s_acc_l * CM_PER_COUNT / dt;
    float vr = (float)s_acc_r * CM_PER_COUNT / dt;
    s_acc_l = s_acc_r = 0;
    s_speed_l += SPEED_LPF * (vl - s_speed_l);
    s_speed_r += SPEED_LPF * (vr - s_speed_r);

    if (mode == CONTROL_COAST) {
        drv8833_coast();
        pid_stop();
        return;
    }
    if (mode == CONTROL_BRAKE) {
        drv8833_brake();
        pid_stop();
        return;
    }

    float tl = s_target_l, tr = s_target_r;
    float tv = s_target_v, tw = s_target_w;
    guard_cmd_t cmd = safety_guard_command(&tl, &tr);
    if (cmd == GUARD_CMD_BRAKE) {
        drv8833_brake();
        pid_stop();
        return;
    }
    /* Gyro yaw-rate damping (200 Hz): counters tyre slip & smooths high-speed corners
     * without interfering with safety-guard brake/backoff overrides. */
    float yaw_k = params()->yaw_k;
    if (cmd == GUARD_CMD_NONE && yaw_k > 0.0f && odom_gyro_active() &&
        (fabsf(tv) > 0.5f || fabsf(tw) > 0.05f)) {
        float dw = yaw_k * (tw - odom_gyro_rate());
        if (dw > YAW_DAMP_MAX_RADS) {
            dw = YAW_DAMP_MAX_RADS;
        } else if (dw < -YAW_DAMP_MAX_RADS) {
            dw = -YAW_DAMP_MAX_RADS;
        }
        float d_wheel = 0.5f * WHEEL_TRACK_CM * dw;
        tl -= d_wheel;
        tr += d_wheel;
    }
    s_pid_running = true;
    float vbat = s_vbat;
    float duty_l = motor_pid_step(&s_pid_l, tl, s_speed_l, vbat, dt);
    float duty_r = motor_pid_step(&s_pid_r, tr, s_speed_r, vbat, dt);

    /* The ADC tape ISR can brake at any instant: decide and write the PWM
     * with it masked, so a brake can never be overwritten by stale duty. */
    uint32_t pm = bsp_irq_save();
    if (safety_guard_brake_pending()) {
        drv8833_brake();
    } else {
        drv8833_set(duty_l, duty_r);
    }
    bsp_irq_restore(pm);
}

/* TIM10 interrupt, 1 kHz. */
void bsp_control_tick_callback(void)
{
    uint32_t t0 = bsp_cycles();
    control_tick();
    uint32_t dt = bsp_cycles() - t0;

    s_last_cyc = dt;
    s_win_sum += dt;
    s_win_n++;
    if (dt > s_win_max) {
        s_win_max = dt;
    }
    if (dt > s_budget_cyc) {
        s_over_budget++;
    }
    if (bsp_control_tick_overrun()) {
        s_overruns++;
    }
    s_ticks++;
}

/* ADC analog-watchdog interrupt: a line sensor crossed the tape threshold. */
void bsp_adc_watchdog_callback(void)
{
    if (s_mode == CONTROL_VELOCITY) {
        safety_guard_line_irq();
    }
}
