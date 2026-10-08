#include "control_task.h"

#include "bsp.h"
#include "drv8833.h"
#include "motor_pid.h"
#include "odometry.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "tcrt5000.h"

#define SPEED_LOOP_DIV 5                 /* 1 kHz / 5 = 200 Hz */
#define SPEED_LOOP_DT  (0.001f * SPEED_LOOP_DIV)
#define SPEED_LPF      0.5f

static volatile control_mode_t s_mode;
static volatile float s_target_l, s_target_r;
static volatile float s_speed_l, s_speed_r;
static volatile float s_vbat = VBAT_NOMINAL_V;
static motor_pid_t s_pid_l, s_pid_r;
static int32_t s_acc_l, s_acc_r;
static uint8_t s_div;
static bool s_pid_running;

void control_task_init(void)
{
    s_mode = CONTROL_COAST;
    s_target_l = s_target_r = 0.0f;
    motor_pid_reset(&s_pid_l);
    motor_pid_reset(&s_pid_r);
    bsp_control_tick_start();
}

void control_task_set_mode(control_mode_t mode) { s_mode = mode; }

void control_task_set_twist(float v_cms, float omega_rads)
{
    float half = 0.5f * WHEEL_TRACK_CM * omega_rads;

    __disable_irq();
    s_target_l = v_cms - half;
    s_target_r = v_cms + half;
    __enable_irq();
}

void control_task_set_vbat(float volts) { s_vbat = volts; }

void control_task_get_wheel_speeds(float *left_cms, float *right_cms)
{
    *left_cms = s_speed_l;
    *right_cms = s_speed_r;
}

static void pid_stop(void)
{
    if (s_pid_running) {
        motor_pid_reset(&s_pid_l);
        motor_pid_reset(&s_pid_r);
        s_pid_running = false;
    }
}

/* TIM10 interrupt. */
void bsp_control_tick_callback(void)
{
    int32_t dl = ENC_LEFT_SIGN * (int32_t)bsp_encoder_left_delta();
    int32_t dr = ENC_RIGHT_SIGN * (int32_t)bsp_encoder_right_delta();

    odom_update_wheels((float)dl * CM_PER_COUNT, (float)dr * CM_PER_COUNT);
    s_acc_l += dl;
    s_acc_r += dr;

    safety_guard_tick_1khz(tcrt5000_on_tape(LINE_LEFT), tcrt5000_on_tape(LINE_RIGHT));

    control_mode_t mode = s_mode;
    if (mode == CONTROL_VELOCITY && safety_guard_brake_pending()) {
        drv8833_brake();                 /* hold the reflex brake between speed-loop runs */
    }

    if (++s_div < SPEED_LOOP_DIV) {
        return;
    }
    s_div = 0;

    float vl = (float)s_acc_l * CM_PER_COUNT / SPEED_LOOP_DT;
    float vr = (float)s_acc_r * CM_PER_COUNT / SPEED_LOOP_DT;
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
    guard_cmd_t cmd = safety_guard_command(&tl, &tr);
    if (cmd == GUARD_CMD_BRAKE) {
        drv8833_brake();
        pid_stop();
        return;
    }
    s_pid_running = true;
    float vbat = s_vbat;
    drv8833_set(motor_pid_step(&s_pid_l, tl, s_speed_l, vbat, SPEED_LOOP_DT),
                motor_pid_step(&s_pid_r, tr, s_speed_r, vbat, SPEED_LOOP_DT));
}

/* ADC analog-watchdog interrupt: a line sensor crossed the tape threshold. */
void bsp_adc_watchdog_callback(void)
{
    if (s_mode == CONTROL_VELOCITY) {
        safety_guard_line_irq();
    }
}
