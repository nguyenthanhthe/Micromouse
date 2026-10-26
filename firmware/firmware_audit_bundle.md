# MICROMOUSE STM32F411 FIRMWARE FULL REPO DUMP
Target MCU: STM32F411CEU6 (Cortex-M4F @ 100MHz, 512KB Flash, 128KB SRAM)
Total Files: 56
Generated on: 2026-10-24 11:37:00

## FILE: firmware/app\app_fsm.c
``c
#include "app_fsm.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "drv8833.h"
#include "golden_path.h"
#include "hc05.h"
#include "link.h"
#include "mpu6050.h"
#include "odometry.h"
#include "params.h"
#include "pure_pursuit.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "sensor_hub.h"
#include "itr1502.h"
#include "tof_ray.h"
#include "ui.h"
#include "vel_profile.h"

#define STEP_MS 10U
#define STEP_DT 0.01f
#define STATS_WINDOW_MS 1000U

/* On-site calibration, no computer needed: the car measures its own gyro
 * bias and its own line threshold while the operator holds it. */
#define CALIB_GYRO_MS        2000U   /* stand still */
#define CALIB_GYRO_SAMPLES   500U    /* gyro samples that must arrive */
#define CALIB_GYRO_GRACE_MS  2000U   /* extra time when the IMU is slow */
#define CALIB_LINE_MS        2000U   /* slide over white and over black */
#define CALIB_DONE_MS        1000U   /* solid LED before going back to ARMED */

/* Below this the pack is nearly empty: the LED switches to the error
 * strobe so the operator notices it before the run. */
#define VBAT_ERROR_V         6.8f

#define UL(x) ((unsigned long)(x))

typedef enum { ST_ARMED, ST_START_DELAY, ST_RUN, ST_RECOVERY, ST_FINISHED, ST_MANUAL, ST_CALIBRATE } state_t;

/* Sub-states of the on-site calibration. */
typedef enum { CAL_WAIT_RELEASE, CAL_GYRO, CAL_LINE, CAL_DONE } calib_t;

static state_t s_state;
static uint32_t s_state_ms;          /* time spent in the current state */
static calib_t s_calib;
static uint32_t s_calib_ms;

/* Run 2 */
static pure_pursuit_t s_pp = { &g_golden_path, 0.0f };
static float s_v_cmd;
static uint32_t s_run_t0_ms, s_release_ms;
static pose_t s_start_pose;
static bool s_resume;
static uint8_t s_ckpt;               /* part line the recovery resumes from */
static uint8_t s_ckpt_sel;           /* part line the next run starts from */
static bool s_wait_release;

/* Run 1 */
static uint8_t s_manual_gear = 5;    /* 1..9, speed = MAN_V * gear / 5 */
static uint32_t s_manual_t0_ms, s_manual_cmd_ms;
static bool s_manual_moving;

/* Link */
static uint32_t s_tlm_period_ms = LINK_TLM_DEFAULT_HZ ? 1000U / LINK_TLM_DEFAULT_HZ : 0U;
static uint32_t s_tlm_ms;
static float s_tlm_s_cm, s_tlm_xte_cm;     /* last tracker output, 0 outside a run */
static uint32_t s_win_ms, s_win_busy_us, s_win_tof;

static uint32_t s_last_ms, s_last_step_ms, s_slow_ms;

static int mm(float cm) { return (int)lroundf(cm * 10.0f); }
static int cdeg(float rad) { return (int)lroundf(rad * 5729.578f); }

static void set_state(state_t st)
{
    s_state = st;
    s_state_ms = 0;
}

/* ------------------------------------------------------------------------ */
static void enter_armed(void)
{
    control_task_set_mode(CONTROL_COAST);
    control_task_set_twist(0.0f, 0.0f);
    safety_guard_arm(false, false);
    safety_guard_reset();
    sensor_hub_set_stationary(true);
    itr1502_calibration_reset();
    ui_clear_events();
    ui_led_pattern(LED_PATTERN_SOLID);
    s_tlm_s_cm = s_tlm_xte_cm = 0.0f;
    set_state(ST_ARMED);
    hc05_printf("# ARMED: START = run, MODE tap = start line, MODE hold = calibrate\n");
}

static void enter_manual(void)
{
    const pose_t pose = { 0.0f, 0.0f, START_HEADING_RAD };   /* origin = where the car stands now */

    odom_reset(&pose);
    sensor_hub_set_stationary(false);
    safety_guard_arm(false, false);
    safety_guard_reset();
    control_task_set_twist(0.0f, 0.0f);
    control_task_set_mode(CONTROL_VELOCITY);
    s_manual_t0_ms = s_manual_cmd_ms = bsp_millis();
    s_manual_moving = false;
    ui_led_pattern(LED_PATTERN_HEARTBEAT);
    ui_clear_events();
    set_state(ST_MANUAL);
    hc05_printf("# MANUAL: W/A/S/D drive, Space stop, 1-9 speed, X finish, M return\n");
}

/* On-site calibration: the car learns its gyro bias and the line threshold
 * by itself. The operator only has to hold the car still and then slide it
 * over the white floor and over the tape. */
static void enter_calibrate(void)
{
    control_task_set_mode(CONTROL_COAST);
    control_task_set_twist(0.0f, 0.0f);
    safety_guard_arm(false, false);
    safety_guard_reset();
    sensor_hub_set_stationary(true);
    mpu6050_bias_restart();          /* a fresh estimate, not the one from ARMED */
    itr1502_capture_reset();
    s_calib = CAL_WAIT_RELEASE;
    s_calib_ms = 0;
    ui_clear_events();
    ui_led_pattern(LED_PATTERN_STROBE);
    set_state(ST_CALIBRATE);
    hc05_printf("# CALIBRATE: release the buttons, stand still (gyro), then slide over white and black (line)\n");
}

static void begin_run(bool resume, uint8_t ckpt)
{
    const path_t *path = &g_golden_path;

    s_resume = resume;
    s_pp.path = path;
    if (!resume) {
        bool floor_ok = itr1502_calibration_commit();
        hc05_printf("# START: gyro bias %d mdps (%s), line thr %u (%s)\n",
                    (int)lroundf(mpu6050_bias_dps() * 1000.0f), sensor_hub_gyro_ready() ? "ok" : "NOT READY",
                    itr1502_threshold(), floor_ok ? "calibrated" : "DEFAULT - check polarity");
        hc05_printf("# origin (0,0) = here; arena = pose + (%d,%d) mm\n", g_path_origin_arena.x_mm,
                    g_path_origin_arena.y_mm);
        /* The path table is stored relative to its own first point, so the
         * run starts at (0, 0) wherever the team put the car down. */
        s_start_pose.x = s_start_pose.y = 0.0f;
        s_start_pose.th = START_HEADING_RAD;
        s_pp.s = 0.0f;
    } else {
        float s = 0.1f * (float)path->ckpt_s_mm[ckpt];
        path_point_at(path, s, &s_start_pose.x, &s_start_pose.y);
        s_start_pose.th = path_heading_at(path, s);
        s_pp.s = s;
        hc05_printf("# RESUME from part line %u\n", ckpt);
    }
    s_release_ms = 0;
    ui_led_pattern(LED_PATTERN_SOLID);   /* the 300 ms start delay */
    set_state(ST_START_DELAY);
}

static void enter_recovery(const char *why)
{
    const path_t *path = s_pp.path;

    /* Emergency stop: kill the drive and short the windings. The brake is
     * applied with the interrupts masked, so the speed loop cannot slip a
     * drive pulse in behind it. */
    uint32_t pm = bsp_irq_save();

    control_task_set_twist(0.0f, 0.0f);
    control_task_set_mode(CONTROL_BRAKE);
    drv8833_brake();
    bsp_irq_restore(pm);

    safety_guard_arm(false, false);
    sensor_hub_set_stationary(true);

    /* Default to the last checkpoint already behind the robot. */
    s_ckpt = 0;
    for (uint8_t k = 0; k < g_path_num_checkpoints; k++) {
        if (0.1f * (float)path->ckpt_s_mm[k] <= s_pp.s) {
            s_ckpt = k;
        }
    }
    s_wait_release = true;
    ui_led_pattern(LED_PATTERN_FAST_STROBE);   /* the error strobe */
    set_state(ST_RECOVERY);
    hc05_printf("# RECOVERY (%s): put the car just past part line %u, MODE = next line, START = resume\n", why, s_ckpt);
}

/* ------------------------------------------------------------------------ */
static void step_armed(void)
{
    itr1502_calibration_feed();

    /* MODE held for 1.5 s: calibrate the car on the spot. */
    if (ui_long_press(BTN_MODE)) {
        enter_calibrate();
        return;
    }
#if LINK_BENCH_MODE
    /* Bench only: START held opens the Run-1 mapping. In competition mode
     * this is compiled out, so a long press can never change the state by
     * accident. */
    if (ui_long_press(BTN_START)) {
        enter_manual();
        return;
    }
#endif
    /* MODE tapped: pick the part line the next run starts from. The LED
     * counts it out, so the operator does not need the screen. */
    if (ui_click(BTN_MODE)) {
        s_ckpt_sel = (uint8_t)((s_ckpt_sel + 1U) % g_path_num_checkpoints);
        ui_led_count_once((uint8_t)(s_ckpt_sel + 1U));
        hc05_printf("# start part line %u of %u (place the car there)\n", s_ckpt_sel, g_path_num_checkpoints);
        return;
    }
    if (ui_click(BTN_START)) {
        begin_run(s_ckpt_sel != 0U, s_ckpt_sel);
        return;
    }

    /* Solid when the car is ready to run, slow blink while it still learns
     * the gyro bias. */
    if (sensor_hub_gyro_ready()) {
        ui_led_pattern(LED_PATTERN_SOLID);
    } else {
        ui_led_blink(500U, 500U);
    }
}

static void step_calibrate(void)
{
    s_calib_ms += STEP_MS;

    switch (s_calib) {
    case CAL_WAIT_RELEASE:
        /* Wait for the buttons: the long press that got us here must not
         * leak into the next phase. */
        if (!ui_is_down(BTN_START) && !ui_is_down(BTN_MODE)) {
            mpu6050_bias_restart();
            itr1502_capture_reset();
            s_calib = CAL_GYRO;
            s_calib_ms = 0;
        }
        break;

    case CAL_GYRO:
        /* The car must stand still: the bias estimator eats the samples
         * while the hub is in the stationary state. */
        if (s_calib_ms >= CALIB_GYRO_MS) {
            uint16_t n = mpu6050_bias_samples();

            if (n >= CALIB_GYRO_SAMPLES || !sensor_hub_imu_ok() ||
                s_calib_ms >= CALIB_GYRO_MS + CALIB_GYRO_GRACE_MS) {
                hc05_printf("# gyro bias %d mdps (%u samples, %s)\n",
                            (int)lroundf(mpu6050_bias_dps() * 1000.0f), (unsigned)n,
                            sensor_hub_gyro_ready() ? "ready" : "NOT READY");
                /* The car is about to be moved by hand: stop the bias
                 * estimator, or the sweep would learn the yaw rate of the
                 * hand instead of the offset of the gyro. */
                sensor_hub_set_stationary(false);
                s_calib = CAL_LINE;
                s_calib_ms = 0;
            }
        }
        break;

    case CAL_LINE:
        /* Slide the car over the white floor and over the black tape: the
         * darkest and the brightest reading fix the threshold. */
        itr1502_capture_feed();
        if (s_calib_ms >= CALIB_LINE_MS) {
            bool ok = itr1502_capture_commit();

            hc05_printf("# line threshold %u (%s)\n", itr1502_threshold(),
                        ok ? "calibrated" : "FAILED - slide the whole car over white AND black");
            s_calib = CAL_DONE;
            s_calib_ms = 0;
        }
        break;

    case CAL_DONE:
        ui_led_pattern(LED_PATTERN_SOLID);
        if (s_calib_ms >= CALIB_DONE_MS) {
            enter_armed();
        }
        break;
    }
}

static void step_start_delay(void)
{
    /* Wait for the finger to leave the button, then a short settle time. */
    s_release_ms = ui_is_down(BTN_START) ? 0U : s_release_ms + STEP_MS;
    if (ui_press_edge(BTN_MODE)) {
        enter_armed();          /* MODE cancels the start */
        return;
    }
    if (s_release_ms < START_DELAY_MS) {
        ui_led_pattern(LED_PATTERN_SOLID);
        return;
    }
    odom_reset(&s_start_pose);
    sensor_hub_set_stationary(false);
    safety_guard_reset();
    s_v_cmd = 0.0f;
    control_task_set_twist(0.0f, 0.0f);
    control_task_set_mode(CONTROL_VELOCITY);
    if (!s_resume) {
        s_run_t0_ms = bsp_millis();
    }
    ui_led_pattern(LED_PATTERN_HEARTBEAT);
    ui_clear_events();
    set_state(ST_RUN);
}

static void step_run(void)
{
    /* Dead-man: if the path tracker stops refreshing, stop the wheels. */
    static uint32_t s_last_tracker_ms;
    if (s_last_tracker_ms != 0 && bsp_millis() - s_last_tracker_ms > 200U) {
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_BRAKE);
        enter_recovery("tracker stalled");
        s_last_tracker_ms = 0;
        return;
    }
    s_last_tracker_ms = bsp_millis();

    const params_t *p = params();
    pure_pursuit_out_t out;
    pose_t pose;

    /* Any button is an emergency stop: brake hard on the press itself, not
     * when the finger comes back up. */
    if (ui_press_edge(BTN_START) || ui_press_edge(BTN_MODE)) {
        enter_recovery("user abort");
        return;
    }
    if (sensor_hub_picked_up()) {
        enter_recovery("picked up");
        return;
    }
    if (safety_guard_tof_gave_up() || safety_guard_line_gave_up()) {
        enter_recovery("blocked");
        return;
    }

    odom_get(&pose);
    /* Argon: Adaptive lookahead scales with speed: tight in curves (7.5cm) to prevent corner-cutting,
     * longer at speed (up to 12cm) for straight stability. */
    float cur_v = fabsf(s_v_cmd);
    float lookahead = p->la_min_cm + p->la_kv_s * cur_v;
    if (lookahead > p->la_max_cm) {
        lookahead = p->la_max_cm;
    } else if (lookahead < p->la_min_cm) {
        lookahead = p->la_min_cm;
    }
    pure_pursuit_update(&s_pp, &pose, lookahead, s_v_cmd, &out);
    const path_t *path = s_pp.path;
    s_tlm_s_cm = out.s;
    s_tlm_xte_cm = out.cross_track;

    if (out.done) {
        uint32_t t = bsp_millis() - s_run_t0_ms;
        control_task_set_mode(CONTROL_BRAKE);
        safety_guard_arm(false, false);
        ui_led_pattern(LED_PATTERN_SOLID);
        set_state(ST_FINISHED);
        hc05_printf("# FINISH t=%lu.%lus line_events=%u tof_events=%u\n", UL(t / 1000U),
                    UL(t % 1000U / 100U), safety_guard_line_events(), safety_guard_tof_events());
        return;
    }

    /* The tape guard is off while the nose legitimately crosses the start and
     * finish lines; everywhere else any tape under a sensor is a boundary. */
    safety_guard_arm(out.s > LINE_GUARD_OFF_START_CM && out.remaining > LINE_GUARD_OFF_END_CM,
                     out.remaining > 10.0f);

    if (safety_guard_active()) {
        /* The guard owns the wheels; restart the ramp from rest afterwards. */
        s_v_cmd = 0.0f;
        control_task_set_twist(0.0f, 0.0f);
        return;
    }

    float v_target = vel_profile_limit(path, out.s, p->cruise_cms, p->decel_cms2, p->a_lat_cms2);
    s_v_cmd = vel_profile_ramp(s_v_cmd, v_target, p->accel_cms2, p->decel_cms2, STEP_DT);

    float v = s_v_cmd, w;
    if (fabsf(out.heading_err) > PIVOT_HEADING_ERR_RAD) {
        /* Pointing well away from the path (e.g. after a resume): turn in place. */
        v = s_v_cmd = 0.0f;
        w = out.heading_err > 0.0f ? PIVOT_OMEGA_RADS : -PIVOT_OMEGA_RADS;
    } else if (!(out.curvature == out.curvature) || fabsf(out.curvature) < 1e-4f) {
        /* Non-finite or degenerate curvature: drive straight instead of
         * dividing by it. */
        w = 0.0f;
    } else {
        w = v * out.curvature;
        if (fabsf(w) > p->omega_max_rads) {
            w = w > 0.0f ? p->omega_max_rads : -p->omega_max_rads;
            /* Do not overwrite the ramp integrator: the velocity profile owns
             * s_v_cmd. Scale the commanded speed instead. */
            v = w / out.curvature;
        }
    }
    control_task_set_twist(v, w);
}

static void step_recovery(void)
{
    if (s_wait_release) {
        if (!ui_is_down(BTN_START) && !ui_is_down(BTN_MODE)) {
            s_wait_release = false;
            ui_clear_events();
        }
        return;
    }
    if (ui_click(BTN_MODE)) {
        s_ckpt = (uint8_t)((s_ckpt + 1U) % g_path_num_checkpoints);
        ui_led_count_once((uint8_t)(s_ckpt + 1U));   /* the error strobe resumes after */
        hc05_printf("# part line %u\n", s_ckpt);
    }
    if (ui_click(BTN_START)) {
        begin_run(true, s_ckpt);
    }
}

static void step_finished(void)
{
    if (s_state_ms >= 1000U) {
        control_task_set_mode(CONTROL_COAST);
    }
    if (ui_click(BTN_MODE)) {
        enter_armed();
    }
}

static void step_manual(void)
{
    uint32_t now = bsp_millis();

    if (ui_click(BTN_MODE)) {
        enter_armed();
        return;
    }
    if (MANUAL_CMD_TIMEOUT_MS != 0U && s_manual_moving && now - s_manual_cmd_ms > MANUAL_CMD_TIMEOUT_MS) {
        control_task_set_twist(0.0f, 0.0f);     /* link lost: stop */
        s_manual_moving = false;
    }
}

static void manual_command(char c)
{
    const params_t *p = params();
    float speed = p->manual_speed_cms * (float)s_manual_gear / 5.0f;
    float turn = p->manual_turn_rads;
    float v = 0.0f, w = 0.0f;

    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= '1' && c <= '9') {
        s_manual_gear = (uint8_t)(c - '0');
        return;
    }
    switch (c) {
    case 'W': v = speed; break;
    case 'S': v = -speed; break;
    case 'A': w = turn; break;
    case 'D': w = -turn; break;
    case 'Q': v = speed; w = turn * 0.6f; break;
    case 'E': v = speed; w = -turn * 0.6f; break;
    case 'Z': v = -speed; w = turn * 0.6f; break;
    case 'C': v = -speed; w = -turn * 0.6f; break;
    case ' ': break;                             /* brake / stop */
    case 'M': enter_armed(); return;             /* remote exit to ARMED */
    case 'X': {
        uint32_t t = bsp_millis() - s_manual_t0_ms;
        hc05_printf("# MAPPING DONE t=%lu.%lus\n", UL(t / 1000U), UL(t % 1000U / 100U));
        break;
    }
    default:
        return;                                  /* ignore CR/LF and noise */
    }
    s_manual_cmd_ms = bsp_millis();
    s_manual_moving = (v != 0.0f || w != 0.0f);
    control_task_set_twist(v, w);
}

static void print_status(void)
{
    const uint16_t *d = sensor_hub_tof_ranges();

    hc05_printf("# state=%d vbat=%dmV imu=%d gyro_ready=%d tof_mask=0x%X d=%u,%u,%u,%u line=%u,%u thr=%u i2c_err=%lu hse=%d "
                "tlm=%lu bench=%d\n",
                (int)s_state, (int)lroundf(sensor_hub_vbat() * 1000.0f), sensor_hub_imu_ok(), sensor_hub_gyro_ready(),
                sensor_hub_tof_present_mask(), d[0], d[1], d[2], d[3], itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT),
                itr1502_threshold(), UL(bsp_i2c_error_count()), bsp_clock_is_hse(),
                UL(s_tlm_period_ms ? 1000U / s_tlm_period_ms : 0U), LINK_BENCH_MODE);
}

/* ToF samples arrive here from the main loop, one sensor at a time. */
static void on_tof_sample(uint8_t sensor, uint16_t range_mm)
{
    pose_t pose;

    if (s_state == ST_RUN) {
        /* The map is known, so a close return that no static cube explains
         * is the random cube (or the car is lost): let the guard stop for it. */
        odom_get(&pose);
        safety_guard_tof_unknown(sensor, range_mm < TOF_UNKNOWN_HALT_MM && !tof_ray_hits_static(&pose, sensor, range_mm));
    } else if (s_state == ST_MANUAL && range_mm <= 600U) {
        float x, y;

        odom_get(&pose);
        tof_ray_hit(&pose, sensor, range_mm, &x, &y);
        link_send("O,%u,%d,%d", sensor, mm(x), mm(y));
    }
}

/* ---- downlink ------------------------------------------------------------
 * $T  state stream at the $TLM rate (default 50 Hz)
 * $L  loop budget, I2C load and link health, once per stats window */
static void send_telemetry(uint32_t now)
{
    const uint16_t *d = sensor_hub_tof_ranges();
    float tl, tr, vl, vr;
    pose_t pose;

    odom_get(&pose);
    control_task_get_targets(&tl, &tr);
    control_task_get_wheel_speeds(&vl, &vr);
    link_send("T,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u", UL(now), (int)s_state, mm(pose.x),
              mm(pose.y), cdeg(pose.th), mm(tl), mm(tr), mm(vl), mm(vr), mm(s_tlm_s_cm), mm(s_tlm_xte_cm), d[0],
              d[1], d[2], d[3], itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT), safety_guard_state());
}

static void loop_stats(uint32_t now, bool emit, bool reset)
{
    control_stats_t cs;
    uint32_t busy = bsp_i2c_busy_us(), tof = sensor_hub_tof_samples();
    uint32_t win = now - s_win_ms ? now - s_win_ms : 1U;

    control_task_stats(&cs, reset);
    if (emit) {
        /* bus_pm: I2C busy time in per mille (us per ms) of the window. */
        link_send("L,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%d,%lu,%lu", UL(now), UL(cs.max_us), UL(cs.avg_us),
                  UL(cs.over_budget), UL(cs.overruns), UL((busy - s_win_busy_us) / win),
                  UL((tof - s_win_tof) * 1000U / win), UL(bsp_i2c_error_count()),
                  (int)lroundf(sensor_hub_vbat() * 1000.0f), UL(bsp_uart_tx_dropped()),
                  UL(s_tlm_period_ms ? 1000U / s_tlm_period_ms : 0U));
    }
    if (reset) {
        s_win_ms = now;
        s_win_busy_us = busy;
        s_win_tof = tof;
    }
}

/* ---- uplink commands -----------------------------------------------------
 * Every '$' command needs a valid checksum except $STOP, which is honoured
 * however it arrives: stopping is always the safe reading of a garbled line. */
enum {
    CMD_ANY_STATE = 1U << 0,   /* also accepted while the car is running */
    CMD_BENCH     = 1U << 1,   /* only with LINK_BENCH_MODE (rule 8.2) */
    CMD_NO_CSUM   = 1U << 2,
};

typedef struct {
    const char *name;
    uint8_t flags;
    void (*fn)(const link_cmd_t *c);
} command_t;

static void send_param(uint8_t i)
{
    char v[16];

    link_format_float(v, sizeof v, params_value(i));
    link_send("P,%s,%s", params_name(i), v);
}

static int param_index(const char *name)
{
    for (uint8_t i = 0; i < params_count(); i++) {
        if (link_streq(name, params_name(i))) {
            return i;
        }
    }
    return -1;
}

static void cmd_stop(const link_cmd_t *c)
{
    (void)c;
    if (s_state == ST_RUN || s_state == ST_START_DELAY) {
        enter_recovery("remote stop");
    } else if (s_state == ST_MANUAL) {
        control_task_set_twist(0.0f, 0.0f);
        s_manual_moving = false;
    }
    link_send("ACK,STOP");
}

static void cmd_ping(const link_cmd_t *c)
{
    (void)c;
    link_send("ACK,PING,%lu", UL(bsp_millis()));
}

static void cmd_get(const link_cmd_t *c)
{
    if (c->argc < 2U) {
        for (uint8_t i = 0; i < params_count(); i++) {
            send_param(i);
        }
        link_send("ACK,GET,%u", params_count());
        return;
    }
    int i = param_index(c->argv[1]);
    if (i < 0) {
        link_send("NAK,GET,NAME");
        return;
    }
    send_param((uint8_t)i);
    link_send("ACK,GET,1");
}

static void cmd_set(const link_cmd_t *c)
{
    float v;
    int i = c->argc >= 3U ? param_index(c->argv[1]) : -1;

    if (i < 0) {
        link_send("NAK,SET,NAME");
    } else if (!link_parse_float(c->argv[2], &v)) {
        link_send("NAK,SET,VALUE");
    } else if (!params_set(params_name((uint8_t)i), v)) {
        link_send("NAK,SET,RANGE");
    } else {
        send_param((uint8_t)i);
        link_send("ACK,SET");
    }
}

static void cmd_def(const link_cmd_t *c)
{
    (void)c;
    params_reset();
    link_send("ACK,DEF");
}

static void cmd_tlm(const link_cmd_t *c)
{
    uint32_t hz;

    if (c->argc >= 2U) {
        if (!link_parse_uint(c->argv[1], &hz) || hz > LINK_TLM_MAX_HZ) {
            link_send("NAK,TLM,VALUE");
            return;
        }
        s_tlm_period_ms = hz ? 1000U / hz : 0U;
    }
    link_send("ACK,TLM,%lu", UL(s_tlm_period_ms ? 1000U / s_tlm_period_ms : 0U));
}

static void cmd_stat(const link_cmd_t *c)
{
    (void)c;
    print_status();
    loop_stats(bsp_millis(), true, false);
    link_send("ACK,STAT");
}

static void cmd_man(const link_cmd_t *c)
{
    (void)c;
    if (s_state != ST_ARMED) {
        link_send("NAK,MAN,STATE");
        return;
    }
    enter_manual();
    link_send("ACK,MAN");
}

static void cmd_arm(const link_cmd_t *c)
{
    (void)c;
    enter_armed();
    link_send("ACK,ARM");
}

static void cmd_cal(const link_cmd_t *c)
{
    if (s_state != ST_ARMED) {
        link_send("NAK,CAL,STATE");          /* the car must be resting on the floor */
    } else if (c->argc >= 2U && link_streq(c->argv[1], "LINE")) {
        if (itr1502_calibration_commit()) {
            link_send("ACK,CAL,LINE,%u", itr1502_threshold());
        } else {
            link_send("NAK,CAL,FLOOR");      /* too dark / too few samples: threshold unchanged */
        }
    } else if (c->argc >= 2U && link_streq(c->argv[1], "GYRO")) {
        mpu6050_bias_restart();
        link_send("ACK,CAL,GYRO");
    } else {
        link_send("NAK,CAL,ARG");
    }
}

static void cmd_run(const link_cmd_t *c)
{
    (void)c;
    if (s_state != ST_ARMED) {
        link_send("NAK,RUN,STATE");
        return;
    }
    begin_run(false, 0U);
    link_send("ACK,RUN");
}

static const command_t k_commands[] = {
    { "STOP", CMD_ANY_STATE | CMD_NO_CSUM, cmd_stop },
    { "PING", CMD_ANY_STATE, cmd_ping },
    { "GET",  CMD_ANY_STATE, cmd_get },
    { "TLM",  CMD_ANY_STATE, cmd_tlm },
    { "STAT", CMD_ANY_STATE, cmd_stat },
    { "MAN",  0U, cmd_man },
    { "ARM",  0U, cmd_arm },
    { "SET",  CMD_BENCH, cmd_set },
    { "DEF",  CMD_BENCH, cmd_def },
    { "CAL",  CMD_BENCH, cmd_cal },
    { "RUN",  CMD_BENCH, cmd_run },
};

static void on_link_command(const link_cmd_t *c)
{
    if (c->argc == 0U) {
        link_send("NAK,?,FORMAT");
        return;
    }
    for (unsigned k = 0; k < sizeof k_commands / sizeof k_commands[0]; k++) {
        const command_t *cmd = &k_commands[k];
        if (!link_streq(c->argv[0], cmd->name)) {
            continue;
        }
        bool running = s_state == ST_RUN || s_state == ST_START_DELAY;
        if (!(cmd->flags & CMD_NO_CSUM) && !(c->has_checksum && c->checksum_ok)) {
            link_send("NAK,%s,CSUM", cmd->name);
        } else if (!(cmd->flags & CMD_ANY_STATE) && running) {
            link_send("NAK,%s,STATE", cmd->name);
        } else if ((cmd->flags & CMD_BENCH) && !LINK_BENCH_MODE) {
            link_send("NAK,%s,LOCKED", cmd->name);
        } else {
            cmd->fn(c);
        }
        return;
    }
    link_send("NAK,%s,UNKNOWN", c->argv[0]);
}

static void service_link(uint32_t now)
{
    (void)now;
    link_cmd_t cmd;
    int budget = 64;                 /* bounded: the tracker must keep running */

    for (int c = hc05_read(); c >= 0 && budget > 0; c = hc05_read()) {
        budget--;
        link_rx_t r = link_rx_byte((uint8_t)c, bsp_millis(), &cmd);
        if (r == LINK_RX_LINE) {
            on_link_command(&cmd);
        } else if (r == LINK_RX_BUSY) {
            continue;
        } else if (c == '?') {
            print_status();
        } else if (s_state == ST_MANUAL) {
            manual_command((char)c);
        } else if (s_state == ST_ARMED && (c == 'm' || c == 'M')) {
            enter_manual();
        }
    }
}

/* The error strobe: a pack that is nearly empty, or a car that stopped for
 * any reason, has to be visible without looking at the screen. The
 * calibration keeps its own 5 Hz strobe, so the alarm waits there. */
static void update_alarm(void)
{
    bool alarm = s_state == ST_RECOVERY;

    if (s_state != ST_CALIBRATE && sensor_hub_vbat() < VBAT_ERROR_V) {
        alarm = true;
    }
    ui_led_alarm(alarm);
}

/* ------------------------------------------------------------------------ */
void app_init(void)
{
    params_reset();
    link_reset();
    drv8833_init();
    itr1502_init();
    hc05_init();
    safety_guard_init();
    ui_led_pattern(LED_PATTERN_SOLID);
    bsp_led_set(true);
    hc05_printf("\n# Mircomouse firmware (" __DATE__ " " __TIME__ ")\n");
    if (LINK_BENCH_MODE) {
        hc05_printf("# BENCH MODE: $SET/$DEF/$CAL/$RUN accepted (LINK_BENCH_MODE 0 for competition)\n");
    }

    sensor_hub_init();
    sensor_hub_on_tof_sample(on_tof_sample);
    control_task_init();
    drv8833_enable(true);
    print_status();
    if (!bsp_clock_is_hse()) {
        hc05_printf("# WARNING: HSE failed, running on HSI\n");
    }
    if (!sensor_hub_imu_ok()) {
        hc05_printf("# WARNING: MPU-6050 missing, heading from encoders only\n");
    }
    if (sensor_hub_tof_present_mask() != (1U << TOF_COUNT) - 1U) {
        hc05_printf("# WARNING: ToF sensor(s) missing, mask=0x%X\n", sensor_hub_tof_present_mask());
    }

    s_last_ms = s_last_step_ms = s_slow_ms = s_tlm_ms = bsp_millis();
    loop_stats(s_last_ms, false, true);
    if (bsp_btn_mode_down()) {
        enter_manual();          /* MODE held at power-up: straight into Run-1 mapping */
    } else {
        enter_armed();
    }
    bsp_iwdg_start();            /* Start IWDG after all sensors/ToF boot successfully */
}

void app_loop(void)
{
    bsp_iwdg_feed();
    sensor_hub_poll();

    uint32_t now = bsp_millis();
    uint32_t elapsed = now - s_last_ms;
    if (elapsed > 50U) {
        elapsed = 50U;
        s_last_ms = now - elapsed;
    }
    while (elapsed > 0U) {
        s_last_ms++;
        ui_update();
        elapsed--;
    }

    service_link(now);

    if (s_tlm_period_ms != 0U && now - s_tlm_ms >= s_tlm_period_ms) {
        s_tlm_ms = now;
        send_telemetry(now);
    }
    if (now - s_win_ms >= STATS_WINDOW_MS) {
        loop_stats(now, s_tlm_period_ms != 0U, true);
    }

    if (now - s_last_step_ms < STEP_MS) {
        return;
    }
    s_last_step_ms = now;
    s_state_ms += STEP_MS;

    switch (s_state) {
    case ST_ARMED:       step_armed(); break;
    case ST_START_DELAY: step_start_delay(); break;
    case ST_RUN:         step_run(); break;
    case ST_RECOVERY:    step_recovery(); break;
    case ST_FINISHED:    step_finished(); break;
    case ST_MANUAL:      step_manual(); break;
    case ST_CALIBRATE:   step_calibrate(); break;
    }
    update_alarm();

    if (s_state != ST_RUN && s_state != ST_MANUAL && now - s_slow_ms >= 1000U) {
        s_slow_ms = now;
        if (sensor_hub_vbat() > 5.0f && sensor_hub_vbat() < VBAT_LOW_V) {
            hc05_printf("# WARNING: battery low %dmV\n", (int)lroundf(sensor_hub_vbat() * 1000.0f));
        }
    }
}

``

## FILE: firmware/app\app_fsm.h
``c
/* Competition state machine.
 *
 *   ARMED ──START──▶ START_DELAY ──▶ RUN ──▶ FINISHED
 *     │ MODE                          │ button / pickup / blocked
 *     ▼                               ▼
 *   CALIBRATE (on site)            RECOVERY ──START──▶ START_DELAY
 *     │ MODE long (1.5 s)             │
 *     └── 2 s gyro + 2 s line ──▶ ARMED
 *
 * ARMED is where the robot sits before the run: it learns the gyro bias and
 * the floor brightness on its own, so the only touch needed is START.
 * Two buttons and one LED are enough for the whole competition:
 *   START  short  - start the run (300 ms delay, then go)
 *   MODE   short  - pick the part line the run starts from (the LED counts it)
 *   MODE   long   - calibrate on the spot (gyro bias, then the line threshold)
 *   any    button - emergency stop while running
 */
#ifndef APP_FSM_H
#define APP_FSM_H

void app_init(void);
void app_loop(void);

#endif

``

## FILE: firmware/app\control_task.c
``c
#include "control_task.h"

#include "bsp.h"
#include "drv8833.h"
#include "motor_pid.h"
#include "odometry.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "itr1502.h"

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
static uint32_t s_last_speed_us;

/* Loop-budget accounting, written by the tick ISR only. */
static uint32_t s_budget_cyc;
static volatile uint32_t s_win_sum, s_win_n, s_win_max;
static volatile uint32_t s_last_cyc, s_over_budget, s_overruns, s_ticks;

void control_task_init(void)
{
    s_mode = CONTROL_COAST;
    s_target_l = s_target_r = 0.0f;
    motor_pid_reset(&s_pid_l);
    motor_pid_reset(&s_pid_r);
    s_budget_cyc = LOOP_BUDGET_US * bsp_cycles_per_us();
    s_last_speed_us = bsp_micros();
    bsp_control_tick_start();
}

void control_task_set_mode(control_mode_t mode) { s_mode = mode; }

void control_task_set_twist(float v_cms, float omega_rads)
{
    float half = 0.5f * WHEEL_TRACK_CM * omega_rads;

    uint32_t pm = bsp_irq_save();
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
    int32_t dl = ENC_LEFT_SIGN * (int32_t)bsp_encoder_left_delta();
    int32_t dr = ENC_RIGHT_SIGN * (int32_t)bsp_encoder_right_delta();

    odom_update_wheels((float)dl * CM_PER_COUNT, (float)dr * CM_PER_COUNT);
    s_acc_l += dl;
    s_acc_r += dr;

    safety_guard_tick_1khz(itr1502_on_tape(LINE_LEFT), itr1502_on_tape(LINE_RIGHT));

    control_mode_t mode = s_mode;
    if (mode == CONTROL_VELOCITY && safety_guard_brake_pending()) {
        drv8833_brake();                 /* hold the reflex brake between speed-loop runs */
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
    guard_cmd_t cmd = safety_guard_command(&tl, &tr);
    if (cmd == GUARD_CMD_BRAKE) {
        drv8833_brake();
        pid_stop();
        return;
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

``

## FILE: firmware/app\control_task.h
``c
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
void control_task_get_wheel_speeds(float *left_cms, float *right_cms);   /* measured */
void control_task_get_targets(float *left_cms, float *right_cms);        /* commanded */
void control_task_stats(control_stats_t *out, bool reset_window);

#endif

``

## FILE: firmware/app\fmt.c
``c
#include "fmt.h"

#include <stdbool.h>

typedef struct {
    char *buf;
    size_t size, len;
} out_t;

static void put(out_t *o, char c)
{
    if (o->len + 1U < o->size) {
        o->buf[o->len] = c;
    }
    o->len++;
}

static void put_uint(out_t *o, unsigned long v, unsigned base, bool upper, bool neg, unsigned width, char pad)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[11];   /* 2^32 - 1 in decimal is 10 digits */
    unsigned n = 0;

    do {
        tmp[n++] = digits[v % base];
        v /= base;
    } while (v != 0U && n < sizeof tmp);

    unsigned total = n + (neg ? 1U : 0U);
    if (neg && pad == '0') {
        put(o, '-');                 /* -0042, not 00-42 */
    }
    for (; total < width; total++) {
        put(o, pad);
    }
    if (neg && pad != '0') {
        put(o, '-');
    }
    while (n > 0U) {
        put(o, tmp[--n]);
    }
}

int fmt_vsnprintf(char *buf, size_t size, const char *f, va_list ap)
{
    out_t o = { buf, size, 0 };

    for (; *f != '\0'; f++) {
        if (*f != '%') {
            put(&o, *f);
            continue;
        }
        f++;
        char pad = ' ';
        unsigned width = 0;
        bool lng = false;
        if (*f == '0') {
            pad = '0';
            f++;
        }
        while (*f >= '0' && *f <= '9') {
            width = width * 10U + (unsigned)(*f - '0');
            f++;
        }
        if (*f == 'l') {
            lng = true;
            f++;
        }
        switch (*f) {
        case 'd':
        case 'i': {
            long v = lng ? va_arg(ap, long) : (long)va_arg(ap, int);
            unsigned long mag = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
            put_uint(&o, mag, 10U, false, v < 0, width, pad);
            break;
        }
        case 'u':
            put_uint(&o, lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 10U, false, false, width, pad);
            break;
        case 'x':
        case 'X':
            put_uint(&o, lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 16U, *f == 'X', false, width, pad);
            break;
        case 'c':
            put(&o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            for (s = s ? s : "(null)"; *s != '\0'; s++) {
                put(&o, *s);
            }
            break;
        }
        case '%':
            put(&o, '%');
            break;
        case '\0':
            f--;                     /* lone '%' at the end: let the loop stop */
            break;
        default:
            put(&o, '%');
            put(&o, *f);
            break;
        }
    }
    if (size > 0U) {
        buf[o.len < size ? o.len : size - 1U] = '\0';
    }
    return (int)o.len;
}

int fmt_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

``

## FILE: firmware/app\fmt.h
``c
/* Bounded printf subset for the telemetry link.
 *
 * Supports %d %i %u %x %X %c %s %%, an optional '0' flag, a field width and
 * the 'l' length modifier - everything the firmware prints. No floats, no
 * heap and no newlib reentrancy struct: newlib's vsnprintf links in
 * malloc/realloc, this keeps the image allocation-free. Output is always
 * NUL-terminated; the return value is the length that would have been
 * written, like snprintf.
 */
#ifndef FMT_H
#define FMT_H

#include <stdarg.h>
#include <stddef.h>

int fmt_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int fmt_snprintf(char *buf, size_t size, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

#endif

``

## FILE: firmware/app\link.c
``c
#include "link.h"

#include <math.h>
#include <stdarg.h>

#include "fmt.h"
#include "hc05.h"

static char s_line[LINK_LINE_MAX + 1U];
static uint8_t s_len;
static bool s_active, s_overflow;
static uint32_t s_start_ms;

static char upper(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c; }

static int hex_val(char c)
{
    c = upper(c);
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

uint8_t link_checksum(const char *s, size_t len)
{
    uint8_t cs = 0;

    for (size_t i = 0; i < len; i++) {
        cs ^= (uint8_t)s[i];
    }
    return cs;
}

bool link_streq(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        if (upper(*a) != upper(*b)) {
            return false;
        }
    }
    return *a == *b;
}

void link_reset(void)
{
    s_active = false;
    s_len = 0;
    s_overflow = false;
}

/* Split s_line in place: checksum suffix, then comma-separated fields. */
static void parse_line(link_cmd_t *cmd)
{
    size_t body = s_len;

    cmd->argc = 0;
    cmd->has_checksum = false;
    cmd->checksum_ok = false;

    for (size_t i = 0; i < s_len; i++) {
        if (s_line[i] == '*') {
            body = i;
            cmd->has_checksum = true;
            /* Exactly two hex digits must follow the '*', then end of line. */
            if (i + 3U == s_len) {
                int hi = hex_val(s_line[i + 1U]), lo = hex_val(s_line[i + 2U]);
                cmd->checksum_ok = hi >= 0 && lo >= 0 &&
                                   link_checksum(s_line, i) == (uint8_t)((hi << 4) | lo);
            }
            break;
        }
    }
    s_line[body] = '\0';
    if (body == 0U) {
        return;
    }

    char *p = s_line;
    cmd->argv[cmd->argc++] = p;
    for (; *p != '\0'; p++) {
        if (*p == ',') {
            *p = '\0';
            if (cmd->argc < LINK_MAX_ARGS) {
                cmd->argv[cmd->argc++] = p + 1;
            }
        }
    }
    for (p = cmd->argv[0]; *p != '\0'; p++) {
        *p = upper(*p);
    }
}

link_rx_t link_rx_byte(uint8_t c, uint32_t now_ms, link_cmd_t *cmd)
{
    if (s_active && now_ms - s_start_ms > LINK_LINE_TIMEOUT_MS) {
        s_active = false;           /* a stray '$' must not swallow the drive keys */
    }
    if (c == '$') {                 /* (re)start a line, even mid-line */
        s_active = true;
        s_len = 0;
        s_overflow = false;
        s_start_ms = now_ms;
        return LINK_RX_BUSY;
    }
    if (!s_active) {
        return LINK_RX_PASS;
    }
    if (c == '\r' || c == '\n') {
        s_active = false;
        if (s_overflow) {
            cmd->argc = 0;
            cmd->has_checksum = cmd->checksum_ok = false;
        } else {
            s_line[s_len] = '\0';
            parse_line(cmd);
        }
        return LINK_RX_LINE;
    }
    if (s_len < LINK_LINE_MAX) {
        s_line[s_len++] = (char)c;
    } else {
        s_overflow = true;
    }
    return LINK_RX_BUSY;
}

void link_send(const char *fmt, ...)
{
    char buf[1U + 120U + 5U];       /* '$' + body + "*CS\n" + NUL */
    va_list ap;

    buf[0] = '$';
    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf + 1, 121U, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    size_t body = (size_t)n < 120U ? (size_t)n : 120U;   /* truncated sentences still get a valid frame */
    uint8_t cs = link_checksum(buf + 1, body);
    static const char hex[] = "0123456789ABCDEF";
    size_t k = 1U + body;
    buf[k++] = '*';
    buf[k++] = hex[cs >> 4];
    buf[k++] = hex[cs & 0x0FU];
    buf[k++] = '\n';
    hc05_write(buf, k);
}

bool link_parse_uint(const char *s, uint32_t *out)
{
    uint32_t v = 0;

    if (s == NULL || *s == '\0') {
        return false;
    }
    for (; *s != '\0'; s++) {
        if (*s < '0' || *s > '9' || v > 429496728U) {
            return false;
        }
        v = v * 10U + (uint32_t)(*s - '0');
    }
    *out = v;
    return true;
}

bool link_parse_float(const char *s, float *out)
{
    bool neg = false, digits = false;
    uint32_t ip = 0, fp = 0, scale = 1;

    if (s == NULL) {
        return false;
    }
    if (*s == '+' || *s == '-') {
        neg = *s == '-';
        s++;
    }
    for (; *s >= '0' && *s <= '9'; s++) {
        if (ip > 9999999U) {
            return false;               /* far outside every parameter range */
        }
        ip = ip * 10U + (uint32_t)(*s - '0');
        digits = true;
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) {
            if (scale < 10000000U) {    /* 7 decimals; the rest is below float precision */
                fp = fp * 10U + (uint32_t)(*s - '0');
                scale *= 10U;
            }
            digits = true;
        }
    }
    if (!digits || *s != '\0') {
        return false;
    }
    float v = (float)ip + (float)fp / (float)scale;
    *out = neg ? -v : v;
    return true;
}

int link_format_float(char *buf, size_t size, float v)
{
    if (!(v == v)) {
        return fmt_snprintf(buf, size, "0.00000");
    }
    if (v > 20000.0f) {
        v = 20000.0f;
    } else if (v < -20000.0f) {
        v = -20000.0f;
    }
    bool neg = v < 0.0f;
    long q = lroundf((neg ? -v : v) * 100000.0f);

    return fmt_snprintf(buf, size, "%s%ld.%05ld", neg ? "-" : "", q / 100000L, q % 100000L);
}

``

## FILE: firmware/app\link.h
``c
/* Ground-station link protocol over the HC-05 (USART1, 115200 8N1).
 *
 * NMEA-style ASCII, one sentence per line:
 *
 *     $<TAG>[,<field>...]*<CS>\n      CS = XOR of the bytes between '$' and '*',
 *                                     as two upper-case hex digits
 *
 * '#' lines are free text for humans and carry no checksum. Single bytes that
 * are not part of a '$' line (W/A/S/D, '?', ...) are passed through to the
 * manual-drive handler unchanged. ASCII keeps the stream readable by a plain
 * terminal and by the agent's serial_read tool; the checksum catches what the
 * Bluetooth link corrupts. Sentences and commands: docs/TELEMETRY_PROTOCOL.md.
 */
#ifndef LINK_H
#define LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINK_LINE_MAX        72U     /* longest command body, without '$' and newline */
#define LINK_MAX_ARGS        6U
#define LINK_LINE_TIMEOUT_MS 1000U   /* an unfinished '$' line is dropped after this */

typedef struct {
    uint8_t argc;                    /* 0: the line was malformed or too long */
    char   *argv[LINK_MAX_ARGS];     /* argv[0] is the command, upper-cased */
    bool    has_checksum;
    bool    checksum_ok;
} link_cmd_t;

typedef enum {
    LINK_RX_PASS = 0,                /* not ours: a single-byte command */
    LINK_RX_BUSY,                    /* consumed, line still incomplete */
    LINK_RX_LINE,                    /* *cmd holds a complete line */
} link_rx_t;

void      link_reset(void);
/* Feed one received byte. cmd's strings point into the link's line buffer and
 * stay valid until the next call. */
link_rx_t link_rx_byte(uint8_t c, uint32_t now_ms, link_cmd_t *cmd);

/* Send "$<body>*CS\n"; body is formatted with fmt.c (no leading '$'). */
void link_send(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

uint8_t link_checksum(const char *s, size_t len);
bool    link_streq(const char *a, const char *b);            /* case-insensitive */
/* Decimal without exponent ("-0.045", "28", "+1.5"); no strtof, which
 * would link in newlib's heap-using strtod. */
bool    link_parse_float(const char *s, float *out);
bool    link_parse_uint(const char *s, uint32_t *out);
/* Fixed 5 decimals ("0.04500"), enough for every tunable parameter. */
int     link_format_float(char *buf, size_t size, float v);

#endif

``

## FILE: firmware/app\main.c
``c
#include "app_fsm.h"
#include "bsp.h"

int main(void)
{
    bsp_init();
    app_init();
    for (;;) {
        app_loop();
    }
}

``

## FILE: firmware/app\robot_config.h
``c
/* Robot, sensor and strategy constants - the one file to edit when tuning.
 *
 * MEASURE = must be measured on the real robot before trusting the run.
 * TUNE    = a sane starting point, expected to change on the bench.
 * Units: cm, s, rad unless the name says otherwise.
 */
#ifndef ROBOT_CONFIG_H
#define ROBOT_CONFIG_H

/* ---- Drive train (sim/params.py) -------------------------------------- */
#define WHEEL_RADIUS_CM          1.6f
#define WHEEL_TRACK_CM           7.2f
/* N20 6 V / 500 rpm = the 1:30 gearbox (seller table in docs/): 7 PPR x4 x 30.
 * MEASURE: turn a wheel 10 times by hand, the counter should move 8400. */
#define ENC_COUNTS_PER_WHEEL_REV 840.0f
#define CM_PER_COUNT             (6.2831853f * WHEEL_RADIUS_CM / ENC_COUNTS_PER_WHEEL_REV)

/* MEASURE: +1/-1 so that "forward" drives both wheels forward and both
 * encoders count up. Check with the bench sketch (bench/bench.ino). */
#define MOTOR_LEFT_SIGN          (+1)
#define MOTOR_RIGHT_SIGN         (+1)
#define ENC_LEFT_SIGN            (+1)
#define ENC_RIGHT_SIGN           (-1)
#define IMU_GYRO_Z_SIGN          (+1)      /* +1 when a left (CCW) turn reads positive */

/* ---- Wheel speed loop (200 Hz) ----------------------------------------
 * Feed-forward from the motor table at 6 V: stall 300 mA -> R = 20 ohm,
 * no-load 30 mA -> 0.6 V lost to friction, the other 5.4 V is back-EMF at
 * 500 rpm = 83.8 cm/s on the 32 mm wheel. `python -m sim.params` prints them. */
#define PID_KV_V_PER_CMS         0.0645f   /* TUNE: back-EMF, volts per cm/s */
#define PID_KS_V                 0.60f     /* TUNE: static friction, volts */
#define PID_KP_V_PER_CMS         0.045f    /* TUNE: scaled with KV, same loop gain as before */
#define PID_KI_V_PER_CM          0.50f     /* TUNE */
#define PID_MAX_VOLTS            6.0f      /* motor rating; the 2S pack reaches 8.4 V */
#define MOTOR_SLEW_RATE_DUTY_MAX 0.20f     /* Argon: max duty change per 5ms loop to prevent inductive spikes */
#define VBAT_NOMINAL_V           7.4f
#define VBAT_DIVIDER             4.03f     /* (100k + 33k) / 33k */
#define VBAT_DIODE_DROP_V        0.0f      /* P-FET AO3401A (Q1) reverse protection, negligible drop */
#define VBAT_LOW_V               6.6f
#define LOOP_BUDGET_US           350U      /* 1 kHz tick must finish within this (reported in $L) */

/* ---- Trajectory tracking ---------------------------------------------- */
#define CRUISE_SPEED_CMS         28.0f     /* safe cruise: clean run beats speed */
#define MIN_SPEED_CMS            6.0f
#define ACCEL_CMS2               60.0f
#define DECEL_CMS2               80.0f
#define OMEGA_MAX_RADS           3.0f
#define LOOKAHEAD_CM             10.0f     /* default fallback lookahead */
#define LOOKAHEAD_MIN_CM         7.5f      /* Argon: tight lookahead in curves to eliminate corner-cutting */
#define LOOKAHEAD_MAX_CM         12.0f     /* smooth stability on straight segments */
#define LOOKAHEAD_KV_S           0.18f     /* adaptive scaling: Ld = clamp(MIN + KV * v, MIN, MAX) */
#define PIVOT_HEADING_ERR_RAD    1.05f     /* beyond this, turn in place first */
#define PIVOT_OMEGA_RADS         2.0f
/* Lateral (centripetal) acceleration limit for cornering: a_lat = v^2 / R
 * <= 3.5 m/s^2 -> a full R = 8.0 cm fillet tops out at 52.9 cm/s. Above the
 * cruise speed it is inert; it binds automatically when CRUISE is raised. */
#define A_LAT_MAX_CMS2           350.0f    /* 3.5 m/s^2 */
#define PP_XTE_GAIN              0.6f      /* cross-track pull-in fraction (0 = plain pure pursuit) */

/* ---- Line sensors (ITR1502SR40A on ADC1 IN8/IN9) ---------------------
 * Everlight ITR1502SR40A/TR8 SMD reflective photointerrupters (SENS1, SENS2).
 * Optimal ground clearance / focal distance: 4.0 mm (range 1.0..6.0 mm).
 * Mapped to ADC1_IN8 (PB0, Left) and ADC1_IN9 (PB1, Right).
 * IR LED emitters enabled via PA8 (LINE_LED_EN -> N-FET Q2).
 * 1: emitter-follower with 22k pull-down: white floor reads HIGH and black tape LOW.
 * Position from axle center: x = +4.87 cm, y = +/-3.27 cm (span 6.54 cm). */
#define LINE_TAPE_IS_LOW         1
#define LINE_DEFAULT_THRESHOLD   1800      /* used until the floor is calibrated */
#define LINE_CONFIRM_SAMPLES     3         /* consecutive 1 kHz samples */
#define LINE_GUARD_OFF_START_CM  25.0f     /* guard off while crossing the start line */
#define LINE_GUARD_OFF_END_CM    32.0f     /* ... and the finish line */
#define LINE_MOUNT_X_CM          4.87f
#define LINE_MOUNT_Y_SPAN_CM     6.54f

/* ---- ToF array --------------------------------------------------------
 * Order follows XSHUT_1..4 (J3: Diag-L +45 deg, J4: Front-L +10 deg,
 * J5: Front-R -10 deg, J6: Diag-R -45 deg).
 * Mount pose is relative to axle center (X=130.78mm, Y=99.19mm):
 * x forward, y left, angle CCW from straight ahead (+X). */
#define TOF_COUNT                4
#define TOF_MOUNT_X_CM           { 4.95f,  5.56f,  5.78f,  5.84f }
#define TOF_MOUNT_Y_CM           { 3.86f,  1.98f, -0.65f, -3.00f }
#define TOF_MOUNT_ANGLE_RAD      { 0.7854f, 0.1745f, -0.1745f, -0.7854f }
#define TOF_HALF_FOV_RAD         0.218f    /* VL53L0X cone: 25 deg full angle */
#define TOF_TIMING_BUDGET_US     20000U
#define TOF_MAX_VALID_MM         2000U
/* Two halt distances. The car knows the static map, so a return that a
 * static cube accounts for is expected - along the golden path they come as
 * close as 82 mm, and 50 mm when the car was put down 1.5 deg off - and only
 * halts the car when a touch is imminent. A return the map does not explain
 * is the random cube: halt early enough to stop (tools/host_sim.c checks both). */
#define TOF_HALT_MM              { 40U, 40U, 40U, 40U }   /* any return, per sensor */
#define TOF_UNKNOWN_HALT_MM      110U      /* a return no static cube explains */
#define TOF_STATIC_TOL_CM        10.0f     /* TUNE: odometry drift allowed when matching a static cube */
#define TOF_HALT_CLEAR_EXTRA_MM  30U
#define TOF_HALT_SAMPLES         2
#define TOF_FLANK_CLEARANCE_CM   8.5f      /* Argon: keep clearance until axle (6.5cm behind) clears obstacle */

/* ---- Safety guard ------------------------------------------------------ */
#define GUARD_BRAKE_MS           80U       /* Argon: firm stop within 80ms */
#define GUARD_BACKOFF_MS         150U      /* Argon: controlled short backoff ~2cm instead of blind 350ms */
#define GUARD_PIVOT_MS           120U      /* gentle 15 deg pivot inward */
#define GUARD_BACKOFF_CMS        7.0f      /* controlled reverse speed */
#define GUARD_PIVOT_CMS          6.0f      /* wheel speed while pivoting inward */
#define GUARD_TOF_BLOCK_MS       1500U     /* blocked this long -> back off and retry */
#define GUARD_TOF_MAX_RETRIES    3         /* then wait for the team (recovery) */
#define GUARD_LINE_MAX_RETRIES   3U        /* tape episodes before handing back to the operator */
#define PICKUP_TILT_G            0.57f     /* ~35 deg; 0 disables pickup detection */
#define PICKUP_TILT_MS           150U

/* ---- Manual mapping (Run 1) -------------------------------------------- */
#define MANUAL_SPEED_CMS         20.0f
#define MANUAL_TURN_RADS         2.0f
#define MANUAL_CMD_TIMEOUT_MS    1000U     /* dead-man; 0 disables */

/* ---- Ground-station link (docs/TELEMETRY_PROTOCOL.md) -------------------
 * Rule 8.2 allows Bluetooth for map scanning and telemetry only. Bench mode
 * additionally accepts $SET/$DEF/$CAL/$RUN; whatever the mode, nothing but
 * $STOP/$PING/$GET/$TLM/$STAT is accepted while the car is running.
 * Set LINK_BENCH_MODE to 0 for competition. */
#define LINK_BENCH_MODE          1
#define LINK_TLM_DEFAULT_HZ      50U       /* $T rate; 100 Hz uses ~85% of the 115200 link */
#define LINK_TLM_MAX_HZ          100U

/* ---- Start procedure ---------------------------------------------------
 * The run starts at pose (0, 0, START_HEADING_RAD): the origin is the car
 * itself when START is released, +Y straight ahead. */
#define START_DELAY_MS           300U      /* after the button is released */
#define START_HEADING_RAD        1.5707963f

#endif

``

## FILE: firmware/app\sensor_hub.c
``c
#include "sensor_hub.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "mpu6050.h"
#include "odometry.h"
#include "safety_guard.h"
#include "vl53l0x.h"

#define TOF_BASE_ADDR      0x30U
#define TOF_STALE_MS       200U     /* no fresh sample for this long -> treat as "no target" */
/* Back-to-back ranging delivers one sample per timing budget. A sensor is
 * not polled again until shortly before its next sample is due, so the bus
 * carries ~1-3 one-byte status probes per sample instead of a poll every 4 ms. */
#define TOF_PERIOD_US      TOF_TIMING_BUDGET_US
#define TOF_EARLY_US       2000U
#define IMU_FALLBACK_US    4000U    /* poll anyway if MPU_INT never fires */
#define IMU_STALE_US       100000U  /* 100 ms without a gyro sample -> encoders only */
#define IMU_MAX_DT_S       0.02f
#define VBAT_PERIOD_MS     20U

static vl53l0x_t s_tof[TOF_COUNT];
static uint16_t s_range[TOF_COUNT];
static uint32_t s_range_ms[TOF_COUNT];
static uint32_t s_tof_due_us[TOF_COUNT];
static uint32_t s_tof_samples;
static uint8_t s_tof_mask, s_tof_next;
static tof_sample_fn s_tof_cb;

static bool s_imu_ok, s_stationary = true;
static volatile bool s_imu_int;
static uint32_t s_imu_last_us;
static uint32_t s_tilt_since_ms;
static bool s_tilted, s_picked_up;

static float s_vbat = VBAT_NOMINAL_V;
static uint32_t s_vbat_ms;
static uint32_t s_tof_poll_us;

void bsp_mpu_int_callback(void) { s_imu_int = true; }

static void tof_bringup(void)
{
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, false);
        s_range[i] = VL53L0X_OUT_OF_RANGE;
    }
    bsp_delay_ms(10);
    s_tof_mask = 0;
    /* One at a time: each sensor boots at 0x29 and is moved to 0x30 + i. */
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        bsp_xshut_write(i, true);
        bsp_delay_ms(5);
        if (vl53l0x_init(&s_tof[i], (uint8_t)(TOF_BASE_ADDR + i), TOF_TIMING_BUDGET_US)) {
            s_tof_mask |= (uint8_t)(1U << i);
            s_tof_due_us[i] = bsp_micros();          /* poll from the start */
        } else {
            bsp_xshut_write(i, false);   /* keep a dead sensor off the default address */
        }
    }
}

void sensor_hub_init(void)
{
    tof_bringup();
    s_imu_ok = mpu6050_init();
    odom_use_gyro(s_imu_ok);
    s_imu_last_us = bsp_micros();
}

void sensor_hub_on_tof_sample(tof_sample_fn fn) { s_tof_cb = fn; }

void sensor_hub_set_stationary(bool stationary)
{
    if (stationary && !s_stationary) {
        mpu6050_bias_restart();
    }
    s_stationary = stationary;
    s_picked_up = false;
    s_tilted = false;
}

static void imu_service(void)
{
    uint32_t now = bsp_micros();
    mpu6050_sample_t m;

    if (!s_imu_ok || (!s_imu_int && now - s_imu_last_us < IMU_FALLBACK_US)) {
        return;
    }
    s_imu_int = false;
    if (!mpu6050_read(&m)) {
        if (now - s_imu_last_us > IMU_STALE_US) {
            odom_use_gyro(false);
        }
        return;
    }
    odom_use_gyro(true);
    float dt = (float)(now - s_imu_last_us) * 1e-6f;
    s_imu_last_us = now;

    if (s_stationary) {
        mpu6050_bias_feed();
    } else if (dt < IMU_MAX_DT_S) {
        odom_set_gyro_rate(m.gyro_z_rads);
    }

#if defined(PICKUP_TILT_G)
    if (PICKUP_TILT_G > 0.0f) {
        bool tilted = fabsf(m.accel_g[0]) > PICKUP_TILT_G || fabsf(m.accel_g[1]) > PICKUP_TILT_G;
        uint32_t ms = bsp_millis();
        if (!tilted) {
            s_tilted = false;
        } else if (!s_tilted) {
            s_tilted = true;
            s_tilt_since_ms = ms;
        } else if (ms - s_tilt_since_ms >= PICKUP_TILT_MS) {
            s_picked_up = true;
        }
    }
#endif
}

static void tof_service(void)
{
    uint32_t now_us = bsp_micros();
    uint32_t now_ms = bsp_millis();
    uint16_t mm;

    if (now_us - s_tof_poll_us < 1000U) {      /* at most one sensor poll per millisecond */
        return;
    }
    s_tof_poll_us = now_us;

    /* Round robin over the sensors whose sample is (nearly) due. */
    for (uint8_t k = 0; k < TOF_COUNT; k++) {
        uint8_t i = (uint8_t)((s_tof_next + k) % TOF_COUNT);

        if (!(s_tof_mask & (1U << i)) || (int32_t)(now_us - s_tof_due_us[i]) < 0) {
            continue;
        }
        s_tof_next = (uint8_t)((i + 1U) % TOF_COUNT);
        if (vl53l0x_poll(&s_tof[i], &mm)) {
            s_range[i] = mm;
            s_range_ms[i] = now_ms;
            s_tof_due_us[i] = now_us + TOF_PERIOD_US - TOF_EARLY_US;
            s_tof_samples++;
            if (s_tof_cb) {
                s_tof_cb(i, mm);
            }
        } else if (now_ms - s_range_ms[i] > TOF_STALE_MS) {
            s_range[i] = VL53L0X_OUT_OF_RANGE;
        }
        break;
    }
    /* Every millisecond, as before: TOF_HALT_SAMPLES counts these calls. */
    safety_guard_tof_update(s_range, TOF_COUNT);
}

static void vbat_service(void)
{
    uint32_t now = bsp_millis();

    if (now - s_vbat_ms < VBAT_PERIOD_MS) {
        return;
    }
    s_vbat_ms = now;
    float v = (float)bsp_adc_vbat() * (3.3f / 4095.0f) * VBAT_DIVIDER + VBAT_DIODE_DROP_V;
    /* Argon: 95/5 EMA filter smooths out 20kHz PWM switching noise without hardware capacitor */
    s_vbat += 0.05f * (v - s_vbat);
    /* On USB power alone the divider reads ~0 V: keep the loop gains sane. */
    control_task_set_vbat(s_vbat > 5.0f ? s_vbat : VBAT_NOMINAL_V);
}

void sensor_hub_poll(void)
{
    imu_service();
    tof_service();
    vbat_service();
}

bool sensor_hub_imu_ok(void) { return s_imu_ok; }
bool sensor_hub_gyro_ready(void) { return !s_imu_ok || mpu6050_bias_ready(); }
uint8_t sensor_hub_tof_present_mask(void) { return s_tof_mask; }
uint32_t sensor_hub_tof_samples(void) { return s_tof_samples; }
const uint16_t *sensor_hub_tof_ranges(void) { return s_range; }
float sensor_hub_vbat(void) { return s_vbat; }
bool sensor_hub_picked_up(void) { return s_picked_up; }

``

## FILE: firmware/app\sensor_hub.h
``c
/* Main-loop sensor servicing: everything on the I2C bus plus the battery. */
#ifndef SENSOR_HUB_H
#define SENSOR_HUB_H

#include <stdbool.h>
#include <stdint.h>

#include "robot_config.h"

typedef void (*tof_sample_fn)(uint8_t sensor, uint16_t range_mm);

void sensor_hub_init(void);                 /* XSHUT sequencing, IMU bring-up */
void sensor_hub_poll(void);                 /* call as often as possible */
void sensor_hub_on_tof_sample(tof_sample_fn fn);

/* true: robot is known to be at rest -> learn the gyro bias, hold the heading.
 * false: integrate the gyro into the odometry heading. */
void sensor_hub_set_stationary(bool stationary);

bool     sensor_hub_imu_ok(void);
bool     sensor_hub_gyro_ready(void);
uint8_t  sensor_hub_tof_present_mask(void);
uint32_t sensor_hub_tof_samples(void);       /* fresh ToF samples since boot, all sensors */
const uint16_t *sensor_hub_tof_ranges(void); /* TOF_COUNT entries, 0xFFFF = none */
float    sensor_hub_vbat(void);
bool     sensor_hub_picked_up(void);         /* tilted past PICKUP_TILT_G */

#endif

``

## FILE: firmware/app\ui.c
``c
#include "ui.h"

#include "bsp.h"

/* ---- LED pattern timing -------------------------------------------------- */
#define LED_HEARTBEAT_ON_MS   100U
#define LED_HEARTBEAT_OFF_MS  900U
#define LED_STROBE_ON_MS      100U
#define LED_STROBE_OFF_MS     100U
#define LED_FAST_ON_MS         50U
#define LED_FAST_OFF_MS        50U
#define LED_COUNT_ON_MS       100U
#define LED_COUNT_OFF_MS      100U
#define LED_COUNT_PAUSE_MS   1000U

/* One independent state machine per button. */
typedef struct {
    bool raw;           /* last raw level from the BSP */
    bool down;          /* debounced level */
    uint32_t raw_ms;    /* when the raw level last changed */
    uint32_t press_ms;  /* when the raw level went down (physical press) */
    uint32_t release_ms;/* when the raw level came up (physical release) */
    bool long_done;     /* the long press of this press already fired */
    bool ev_press;      /* pending "pressed" edge */
    bool ev_click;      /* pending short click */
    bool ev_long;       /* pending long press */
} btn_t;

static btn_t s_btn[BTN_COUNT];

typedef enum { LM_OFF = 0, LM_SOLID, LM_BLINK } led_mode_t;

static led_mode_t s_mode = LM_OFF;
static uint16_t s_on_ms, s_off_ms;
static uint8_t s_count;             /* flashes in the counted overlay */
static bool s_count_active;
static bool s_count_once;           /* the overlay ends after one round */
static uint32_t s_count_ms;         /* phase of the counted overlay */
static bool s_alarm;                /* force the fast strobe */
static uint32_t s_phase_ms;         /* phase of the base pattern */
static uint32_t s_last_ms;
static bool s_time_ready;

/* ------------------------------------------------------------------------ */
static void led_set_mode(led_mode_t m, uint16_t on_ms, uint16_t off_ms)
{
    /* Only a real change restarts the pattern: the state machine asks for
     * its pattern every 10 ms and the phase must not be reset each time. */
    if (s_mode != m || s_on_ms != on_ms || s_off_ms != off_ms) {
        s_mode = m;
        s_on_ms = on_ms;
        s_off_ms = off_ms;
        s_phase_ms = 0;
        s_count_active = false;     /* a new pattern drops the counted overlay */
        s_count_ms = 0;
    }
}

static bool led_level(void)
{
    if (s_count_active && s_count > 0U) {
        uint32_t flash = (uint32_t)LED_COUNT_ON_MS + (uint32_t)LED_COUNT_OFF_MS;
        uint32_t body = (uint32_t)s_count * flash;
        uint32_t t = s_count_ms % (body + (uint32_t)LED_COUNT_PAUSE_MS);

        /* Each flash is LED_COUNT_ON_MS on, LED_COUNT_OFF_MS off; the rest
         * of the cycle is the pause. */
        return (t < body) && ((t % flash) < (uint32_t)LED_COUNT_ON_MS);
    }
    if (s_alarm) {
        return (s_phase_ms % ((uint32_t)LED_FAST_ON_MS + (uint32_t)LED_FAST_OFF_MS)) < LED_FAST_ON_MS;
    }
    switch (s_mode) {
    case LM_SOLID:
        return true;
    case LM_BLINK:
        if ((uint32_t)s_on_ms + (uint32_t)s_off_ms == 0U) {
            return false;
        }
        return (s_phase_ms % ((uint32_t)s_on_ms + (uint32_t)s_off_ms)) < (uint32_t)s_on_ms;
    default:
        return false;
    }
}

static void led_update(uint32_t now)
{
    uint32_t dt;

    if (!s_time_ready) {
        s_time_ready = true;
        s_last_ms = now;
    }
    dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 1000U) {
        dt = 1000U;          /* a long stall must not fast-forward the pattern */
    }
    s_phase_ms += dt;

    if (s_count_active) {
        uint32_t flash = (uint32_t)LED_COUNT_ON_MS + (uint32_t)LED_COUNT_OFF_MS;
        uint32_t cycle = (uint32_t)s_count * flash + (uint32_t)LED_COUNT_PAUSE_MS;

        s_count_ms += dt;
        if (s_count_once && s_count_ms >= cycle) {
            s_count_active = false;
            s_count_ms = 0;
        }
    }
    bsp_led_set(led_level());
}

/* ------------------------------------------------------------------------ */
void ui_update(void)
{
    const bool raw[BTN_COUNT] = { bsp_btn_start_down(), bsp_btn_mode_down() };
    uint32_t now = bsp_millis();

    for (int i = 0; i < BTN_COUNT; i++) {
        btn_t *b = &s_btn[i];
        bool settled;

        if (raw[i] != b->raw) {
            b->raw = raw[i];
            b->raw_ms = now;
            if (!raw[i]) {
                b->release_ms = now;      /* the physical release */
            }
        }
        /* Both edges are debounced: a contact that bounces for a few
         * milliseconds must not look like a release. */
        settled = (now - b->raw_ms) >= UI_DEBOUNCE_MS;

        if (!b->down) {
            if (raw[i] && settled) {
                b->down = true;
                b->press_ms = b->raw_ms;     /* the physical press, not the debounce */
                b->long_done = false;
                b->ev_press = true;
            }
        } else if (!raw[i] && settled) {
            /* Released: a click is a press that did not last too long. */
            uint32_t held = b->release_ms - b->press_ms;

            b->down = false;
            if (!b->long_done && held >= UI_CLICK_MIN_MS && held <= UI_CLICK_MAX_MS) {
                b->ev_click = true;
            }
        } else if (!b->long_done && (now - b->press_ms) >= UI_LONG_PRESS_MS) {
            b->long_done = true;
            b->ev_long = true;
        }
    }
    led_update(now);
}

bool ui_click(button_t b)
{
    bool v = s_btn[b].ev_click;

    s_btn[b].ev_click = false;
    return v;
}

bool ui_long_press(button_t b)
{
    bool v = s_btn[b].ev_long;

    s_btn[b].ev_long = false;
    return v;
}

bool ui_press_edge(button_t b)
{
    bool v = s_btn[b].ev_press;

    s_btn[b].ev_press = false;
    return v;
}

bool ui_is_down(button_t b) { return s_btn[b].down; }

void ui_clear_events(void)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        s_btn[i].ev_press = false;
        s_btn[i].ev_click = false;
        s_btn[i].ev_long = false;
    }
}

/* ------------------------------------------------------------------------ */
void ui_led_pattern(led_pattern_t p)
{
    switch (p) {
    case LED_PATTERN_OFF:          led_set_mode(LM_OFF, 0U, 0U); break;
    case LED_PATTERN_SOLID:        led_set_mode(LM_SOLID, 0U, 0U); break;
    case LED_PATTERN_HEARTBEAT:    led_set_mode(LM_BLINK, LED_HEARTBEAT_ON_MS, LED_HEARTBEAT_OFF_MS); break;
    case LED_PATTERN_STROBE:       led_set_mode(LM_BLINK, LED_STROBE_ON_MS, LED_STROBE_OFF_MS); break;
    case LED_PATTERN_FAST_STROBE:  led_set_mode(LM_BLINK, LED_FAST_ON_MS, LED_FAST_OFF_MS); break;
    }
}

void ui_led_blink(uint16_t on_ms, uint16_t off_ms) { led_set_mode(LM_BLINK, on_ms, off_ms); }

void ui_led_solid(bool on) { ui_led_pattern(on ? LED_PATTERN_SOLID : LED_PATTERN_OFF); }

void ui_led_count(uint8_t n)
{
    if (n == 0U) {
        n = 1U;
    } else if (n > UI_LED_COUNT_MAX) {
        n = UI_LED_COUNT_MAX;
    }
    s_count = n;
    s_count_active = true;
    s_count_once = false;
    s_count_ms = 0;
}

void ui_led_count_once(uint8_t n)
{
    ui_led_count(n);
    s_count_once = true;
}

void ui_led_alarm(bool on)
{
    if (s_alarm != on) {
        s_alarm = on;
        s_phase_ms = 0;
    }
}

``

## FILE: firmware/app\ui.h
``c
/* Two-button user interface: gesture recognition and the status LED.
 *
 * The buttons are read through the BSP (the pin polarity is handled there),
 * so this module never touches a pin itself. Nothing blocks: the LED
 * patterns come from a millisecond phase counter and the button events are
 * consumed by the reader, so the 10 Hz state machine never misses or repeats
 * an event.
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BTN_START = 0, BTN_MODE = 1, BTN_COUNT } button_t;

/* Gesture timings, milliseconds. */
#define UI_DEBOUNCE_MS     30U    /* a level must be stable this long to count */
#define UI_CLICK_MIN_MS    30U    /* shorter: contact bounce, not a click */
#define UI_CLICK_MAX_MS    400U   /* longer: not a click any more */
#define UI_LONG_PRESS_MS   1500U  /* held this long: long press */

/* Call once per millisecond from the main loop. */
void ui_update(void);

/* Short click: pressed and released within UI_CLICK_MIN..UI_CLICK_MAX_MS.
 * The event is consumed by the read, so it fires exactly once per click. */
bool ui_click(button_t b);
/* Long press: the button was held for at least UI_LONG_PRESS_MS. The event
 * fires while the button is still down. */
bool ui_long_press(button_t b);
/* The press itself (already debounced), consumed by the read: react on the
 * way down, e.g. an emergency stop. */
bool ui_press_edge(button_t b);
/* The button is held right now (debounced). */
bool ui_is_down(button_t b);
/* Drop every pending event: used when a state change invalidates them. */
void ui_clear_events(void);

/* ---- LED -----------------------------------------------------------------
 * One LED, a few named patterns. ui_update() refreshes them; nothing here
 * waits.
 */
typedef enum {
    LED_PATTERN_OFF = 0,
    LED_PATTERN_SOLID,        /* steady on: ready */
    LED_PATTERN_HEARTBEAT,    /* 100 ms on / 900 ms off: running */
    LED_PATTERN_STROBE,       /* 100 / 100 ms (5 Hz): calibrating */
    LED_PATTERN_FAST_STROBE,  /* 50 / 50 ms (10 Hz): error */
} led_pattern_t;

#define UI_LED_COUNT_MAX 24U   /* the arena has 24 part lines */

void ui_led_pattern(led_pattern_t p);
void ui_led_blink(uint16_t on_ms, uint16_t off_ms);   /* custom timing */
void ui_led_solid(bool on);
/* N flashes + a 1 s pause, repeating until another pattern is set. */
void ui_led_count(uint8_t n);
/* One round of N flashes + a 1 s pause, then the base pattern again. */
void ui_led_count_once(uint8_t n);
/* Force the fast strobe (battery / emergency) on top of the base pattern. */
void ui_led_alarm(bool on);

#endif

``

## FILE: firmware/bsp\bsp.h
``c
/* Board support for the Mircomouse carrier (STM32F411CEU6 Black Pill V3.1).
 * Pin map: docs/GPIO_MAP.md.
 */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4xx_hal.h"

/* ---- system / time ----------------------------------------------------- */
void     bsp_init(void);              /* clocks, GPIO, timers, ADC, I2C, USART */
bool     bsp_clock_is_hse(void);      /* false: running on the HSI fallback */
uint32_t bsp_millis(void);
uint32_t bsp_micros(void);            /* free-running, wraps after ~71 min */
void     bsp_delay_ms(uint32_t ms);
void     bsp_iwdg_start(void);        /* Independent Watchdog ~200ms */
void     bsp_iwdg_feed(void);

/* DWT cycle counter (84 MHz core clock): for loop-budget measurement. */
static inline uint32_t bsp_cycles(void) { return DWT->CYCCNT; }
static inline uint32_t bsp_cycles_per_us(void) { return SystemCoreClock / 1000000U; }

/* Nestable critical section: mask every interrupt, restore the previous
 * PRIMASK (so it is safe to call from code that already masked them). */
static inline uint32_t bsp_irq_save(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}
static inline void bsp_irq_restore(uint32_t primask) { __set_PRIMASK(primask); }

/* ---- GPIO --------------------------------------------------------------- */
void bsp_led_set(bool on);
void bsp_line_led_enable(bool on);    /* PA8: Q2 gate to enable line sensor IR LEDs */
bool bsp_btn_start_down(void);        /* raw, active low on the pin */
bool bsp_btn_mode_down(void);
void bsp_motor_sleep(bool awake);     /* DRV8833 nSLEEP */
void bsp_xshut_write(uint8_t index, bool high);   /* index 0..3 = XSHUT_1..4 */
void bsp_mpu_int_callback(void);      /* weak; MPU_INT rising edge (ISR context) */

/* ---- motor PWM: TIM2 CH1..4, 20 kHz ------------------------------------- */
#define BSP_PWM_MAX 4200U
void bsp_pwm_init(void);
void bsp_pwm_set(uint16_t in1, uint16_t in2, uint16_t in3, uint16_t in4);

/* ---- quadrature encoders: TIM3 (left), TIM4 (right) --------------------- */
void    bsp_encoder_init(void);
int16_t bsp_encoder_left_delta(void);  /* counts since the previous call */
int16_t bsp_encoder_right_delta(void);

/* ---- ADC1: line sensors (injected, watchdog) + battery (regular) -------- */
void     bsp_adc_init(void);
uint16_t bsp_adc_line_left(void);
uint16_t bsp_adc_line_right(void);
uint16_t bsp_adc_vbat(void);
void     bsp_adc_watchdog_window(uint16_t low, uint16_t high);
void     bsp_adc_watchdog_irq(bool enable);
void     bsp_adc_watchdog_callback(void);  /* weak; a line sample left the window (ISR) */

/* ---- I2C1, 400 kHz ------------------------------------------------------ */
void bsp_i2c_init(void);
bool bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len);
bool bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len);
uint32_t bsp_i2c_error_count(void);
uint32_t bsp_i2c_busy_us(void);       /* cumulative time spent inside transfers */

/* ---- USART1 (HC-05) ----------------------------------------------------- */
void   bsp_uart_init(uint32_t baud);
int    bsp_uart_getc(void);                         /* -1 when empty */
size_t bsp_uart_write(const void *data, size_t len); /* non-blocking, drops on overflow */
uint32_t bsp_uart_tx_dropped(void);                 /* bytes lost to a full TX ring */

/* ---- 1 kHz control tick (TIM10) ----------------------------------------- */
void bsp_control_tick_start(void);
void bsp_control_tick_callback(void);  /* weak; called from the timer ISR */
bool bsp_control_tick_overrun(void);   /* the next tick is already pending */

#endif

``

## FILE: firmware/bsp\bsp_adc.c
``c
/* ADC1, free running:
 *   regular  group: IN4 (PA4, battery divider)
 *   injected group: IN8 (PB0, line left), IN9 (PB1, line right), auto-injected
 *                   after every regular conversion.
 * The analog watchdog guards the injected group only, so a line sensor
 * crossing the tape threshold raises an interrupt within one scan (~40 us)
 * without the battery channel ever tripping it.
 */
#include "bsp.h"

void bsp_adc_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    g.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g);

    ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;   /* PCLK2 / 4 = 21 MHz */

    /* Sample times: 480 cycles for the high-impedance battery divider,
     * 84 cycles for the line sensors. */
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP8_Pos) | (4U << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    /* 2 injected conversions use JSQ3, JSQ4; results land in JDR1, JDR2. */
    ADC1->JSQR = (1U << ADC_JSQR_JL_Pos) | (8U << ADC_JSQR_JSQ3_Pos) | (9U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN;
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_ADON;
    for (volatile uint32_t i = 0; i < 2000U; i++) {}  /* tSTAB */
    ADC1->SR = 0;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    HAL_NVIC_SetPriority(ADC_IRQn, 0, 0);             /* highest: tape reflex */
    HAL_NVIC_EnableIRQ(ADC_IRQn);
}

uint16_t bsp_adc_line_left(void) { return (uint16_t)ADC1->JDR1; }
uint16_t bsp_adc_line_right(void) { return (uint16_t)ADC1->JDR2; }
uint16_t bsp_adc_vbat(void) { return (uint16_t)ADC1->DR; }

void bsp_adc_watchdog_window(uint16_t low, uint16_t high)
{
    ADC1->LTR = low & 0x0FFFU;
    ADC1->HTR = high & 0x0FFFU;
}

void bsp_adc_watchdog_irq(bool enable)
{
    if (enable) {
        ADC1->SR = ~ADC_SR_AWD;
        ADC1->CR1 |= ADC_CR1_AWDIE;
    } else {
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
    }
}

__attribute__((weak)) void bsp_adc_watchdog_callback(void) {}

void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_AWD) && (ADC1->CR1 & ADC_CR1_AWDIE)) {
        /* One shot: the 1 kHz tick confirms the event and re-arms. */
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
        ADC1->SR = ~ADC_SR_AWD;
        bsp_adc_watchdog_callback();
    }
}

``

## FILE: firmware/bsp\bsp_encoder.c
``c
/* Hardware quadrature decoding (x4): TIM3 on PA6/PA7 (left), TIM4 on PB6/PB7 (right). */
#include "bsp.h"

static uint16_t s_last_left, s_last_right;

static void encoder_timer_init(TIM_TypeDef *tim)
{
    tim->PSC = 0;
    tim->ARR = 0xFFFFU;
    /* TI1/TI2 mapped to IC1/IC2 with a short digital filter against motor noise. */
    tim->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
                 (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    tim->CCER = 0;
    tim->SMCR = 3U << TIM_SMCR_SMS_Pos;   /* encoder mode 3: count on both inputs */
    tim->CNT = 0;
    tim->CR1 = TIM_CR1_CEN;
}

void bsp_encoder_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_TIM4_CLK_ENABLE();

    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF2_TIM3;
    g.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    HAL_GPIO_Init(GPIOA, &g);
    g.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(GPIOB, &g);

    encoder_timer_init(TIM3);
    encoder_timer_init(TIM4);
    s_last_left = s_last_right = 0;
}

int16_t bsp_encoder_left_delta(void)
{
    uint16_t now = (uint16_t)TIM3->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_left);
    s_last_left = now;
    return d;
}

int16_t bsp_encoder_right_delta(void)
{
    uint16_t now = (uint16_t)TIM4->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_right);
    s_last_right = now;
    return d;
}

``

## FILE: firmware/bsp\bsp_i2c.c
``c
/* I2C1 on PB8 (SCL) / PB9 (SDA), 400 kHz, shared by the MPU-6050 and 4x VL53L0X.
 * Blocking transfers with a short timeout; main-loop context only.
 */
#include "bsp.h"

#define I2C_TIMEOUT_MS 5U

static I2C_HandleTypeDef s_i2c;
static uint32_t s_errors;
static uint32_t s_busy_us;

static void pins_as_i2c(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_AF_OD;
    g.Pull = GPIO_NOPULL;            /* external 4.7k pull-ups */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &g);
}

static void short_delay(void)
{
    for (volatile uint32_t i = 0; i < 200U; i++) {}
}

/* A slave interrupted mid-byte can hold SDA low forever: clock it out, then
 * issue a STOP. Also clears the F4 "BUSY stuck after reset" condition. */
static void bus_unstick(void)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_OUTPUT_OD;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8 | GPIO_PIN_9, GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOB, &g);

    for (int i = 0; i < 9 && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_9) == GPIO_PIN_RESET; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
        short_delay();
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
        short_delay();
    }
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET);   /* STOP: SDA rises while SCL high */
    short_delay();
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
    short_delay();
}

static void peripheral_init(void)
{
    bus_unstick();
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    pins_as_i2c();

    s_i2c.Instance = I2C1;
    s_i2c.Init.ClockSpeed = 400000U;
    s_i2c.Init.DutyCycle = I2C_DUTYCYCLE_2;
    s_i2c.Init.OwnAddress1 = 0;
    s_i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    s_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    s_i2c.State = HAL_I2C_STATE_RESET;
    (void)HAL_I2C_Init(&s_i2c);
}

void bsp_i2c_init(void)
{
    __HAL_RCC_I2C1_CLK_ENABLE();
    peripheral_init();
}

static bool finish(HAL_StatusTypeDef st)
{
    if (st == HAL_OK) {
        return true;
    }
    s_errors++;
    /* NACK is a normal "device absent" answer; anything else means the bus
     * itself is in trouble and needs a reset. */
    if (HAL_I2C_GetError(&s_i2c) != HAL_I2C_ERROR_AF) {
        peripheral_init();
    }
    return false;
}

bool bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len)
{
    uint32_t t0 = bsp_micros();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&s_i2c, (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                             (uint8_t *)data, len, I2C_TIMEOUT_MS);
    s_busy_us += bsp_micros() - t0;
    return finish(st);
}

bool bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len)
{
    uint32_t t0 = bsp_micros();
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&s_i2c, (uint16_t)(addr7 << 1), reg, I2C_MEMADD_SIZE_8BIT,
                                            data, len, I2C_TIMEOUT_MS);
    s_busy_us += bsp_micros() - t0;
    return finish(st);
}

uint32_t bsp_i2c_error_count(void) { return s_errors; }
uint32_t bsp_i2c_busy_us(void) { return s_busy_us; }

``

## FILE: firmware/bsp\bsp_pwm.c
``c
/* TIM2 CH1..4 on PA0..PA3: four phase-locked 20 kHz PWM outputs for the DRV8833. */
#include "bsp.h"

void bsp_pwm_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLDOWN;          /* motors coast while the MCU is in reset */
    g.Speed = GPIO_SPEED_FREQ_MEDIUM;
    g.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(GPIOA, &g);

    TIM2->PSC = 0;
    TIM2->ARR = BSP_PWM_MAX - 1U;    /* 84 MHz / 4200 = 20 kHz */
    /* PWM mode 1 with preload on all four channels. */
    TIM2->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM2->CCMR2 = (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE | (6U << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    TIM2->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void bsp_pwm_set(uint16_t in1, uint16_t in2, uint16_t in3, uint16_t in4)
{
    TIM2->CCR1 = in1 > BSP_PWM_MAX ? BSP_PWM_MAX : in1;
    TIM2->CCR2 = in2 > BSP_PWM_MAX ? BSP_PWM_MAX : in2;
    TIM2->CCR3 = in3 > BSP_PWM_MAX ? BSP_PWM_MAX : in3;
    TIM2->CCR4 = in4 > BSP_PWM_MAX ? BSP_PWM_MAX : in4;
}

``

## FILE: firmware/bsp\bsp_system.c
``c
/* Clock tree, GPIO, time base and the 1 kHz control tick. */
#include "bsp.h"

static bool s_hse_ok;

/* 84 MHz from the 25 MHz HSE; falls back to the 16 MHz HSI if the crystal
 * does not start, so the robot still runs (with a less accurate UART baud). */
static void clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 25;
    osc.PLL.PLLN = 336;
    osc.PLL.PLLP = RCC_PLLP_DIV4;
    osc.PLL.PLLQ = 7;
    s_hse_ok = (HAL_RCC_OscConfig(&osc) == HAL_OK);
    if (!s_hse_ok) {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSEState = RCC_HSE_OFF;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        osc.PLL.PLLM = 16;
        (void)HAL_RCC_OscConfig(&osc);
    }

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;   /* 42 MHz, timers 84 MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV1;   /* 84 MHz */
    (void)HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2);
}

static void gpio_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_SYSCFG_CLK_ENABLE();

    /* Outputs: PA5 MOT_EEP, PA8 LINE_LED_EN, PB10 LED_STATUS, PB12..15 XSHUT_1..4.
     * Note: LED_STATUS on PB10 is active-low (cathode on PB10, anode to +3V3 via R17).
     * Set PB10 high so LED starts OFF.
     * Set PA8 high to enable line sensor IR LEDs via N-FET Q2. */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_PIN_RESET);
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin = GPIO_PIN_5 | GPIO_PIN_8;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_10;
    HAL_GPIO_Init(GPIOB, &g);
    /* XSHUT lines have 10k pull-ups to 3V3: drive them open-drain. */
    g.Mode = GPIO_MODE_OUTPUT_OD;
    g.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOB, &g);

    /* Buttons: PA15 BTN_START, PB5 BTN_MODE (active low, external 10k pull-ups). */
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Pin = GPIO_PIN_15;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &g);

    /* PC13 MPU_INT: rising edge = data ready. */
    g.Mode = GPIO_MODE_IT_RISING;
    g.Pull = GPIO_PULLDOWN;
    g.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOC, &g);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 4, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* TIM5: 32-bit microsecond counter. */
static void micros_init(void)
{
    __HAL_RCC_TIM5_CLK_ENABLE();
    TIM5->PSC = (2U * HAL_RCC_GetPCLK1Freq() / 1000000U) - 1U;
    TIM5->ARR = 0xFFFFFFFFU;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->CR1 = TIM_CR1_CEN;
}

/* DWT cycle counter: one count per core clock, read by bsp_cycles(). */
static void cycles_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void bsp_init(void)
{
    HAL_Init();
    clock_init();
    gpio_init();
    micros_init();
    cycles_init();
    bsp_pwm_init();
    bsp_encoder_init();
    bsp_adc_init();
    bsp_i2c_init();
    bsp_uart_init(115200U);
}

bool bsp_clock_is_hse(void) { return s_hse_ok; }
uint32_t bsp_millis(void) { return HAL_GetTick(); }
uint32_t bsp_micros(void) { return TIM5->CNT; }
void bsp_delay_ms(uint32_t ms) { HAL_Delay(ms); }

/* LED2 hangs from +3V3 through R17; the pin sinks it (active low). */
void bsp_led_set(bool on) { HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, on ? GPIO_PIN_RESET : GPIO_PIN_SET); }
void bsp_line_led_enable(bool on) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, on ? GPIO_PIN_SET : GPIO_PIN_RESET); }
bool bsp_btn_start_down(void) { return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_RESET; }
bool bsp_btn_mode_down(void) { return HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET; }
void bsp_motor_sleep(bool awake) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, awake ? GPIO_PIN_SET : GPIO_PIN_RESET); }

void bsp_xshut_write(uint8_t index, bool high)
{
    if (index < 4U) {
        HAL_GPIO_WritePin(GPIOB, (uint16_t)(GPIO_PIN_12 << index), high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

/* ---- 1 kHz control tick on TIM10 ---------------------------------------- */
void bsp_control_tick_start(void)
{
    __HAL_RCC_TIM10_CLK_ENABLE();
    TIM10->PSC = (HAL_RCC_GetPCLK2Freq() / 1000000U) - 1U;
    TIM10->ARR = 1000U - 1U;
    TIM10->EGR = TIM_EGR_UG;
    TIM10->SR = 0;
    TIM10->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
    TIM10->CR1 = TIM_CR1_CEN;
}

void bsp_iwdg_start(void)
{
    IWDG->KR = 0xCCCCU;          /* Start IWDG counter */
    IWDG->KR = 0x5555U;          /* Unlock write access to PR and RLR */
    IWDG->PR = IWDG_PR_PR_2;     /* Prescaler /64 -> 32 kHz / 64 = 500 Hz (2 ms nominal) */
    IWDG->RLR = 100U - 1U;       /* 100 * 2 ms = ~200 ms timeout */
    IWDG->KR = 0xAAAAU;          /* Reload */
}

void bsp_iwdg_feed(void)
{
    IWDG->KR = 0xAAAAU;          /* Reload counter */
}

/* Called at the end of the tick: the update flag set again means the
 * callback ran for a full period and the next tick is already late. */
bool bsp_control_tick_overrun(void) { return (TIM10->SR & TIM_SR_UIF) != 0U; }

__attribute__((weak)) void bsp_control_tick_callback(void) {}
__attribute__((weak)) void bsp_mpu_int_callback(void) {}

/* ---- interrupt handlers -------------------------------------------------- */
void SysTick_Handler(void) { HAL_IncTick(); }

void TIM1_UP_TIM10_IRQHandler(void)
{
    if (TIM10->SR & TIM_SR_UIF) {
        TIM10->SR = ~TIM_SR_UIF;
        bsp_control_tick_callback();
    }
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR13) {
        EXTI->PR = EXTI_PR_PR13;
        bsp_mpu_int_callback();
    }
}

static void fault_stop(void)
{
    /* Motors off first: outputs low coasts the DRV8833, nSLEEP low disables it. */
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    GPIOA->BSRR = (uint32_t)GPIO_PIN_5 << 16;
    for (;;) {
        GPIOB->ODR ^= GPIO_PIN_10;
        for (volatile uint32_t i = 0; i < 400000U; i++) {}
    }
}

void NMI_Handler(void) { fault_stop(); }
void HardFault_Handler(void) { fault_stop(); }
void MemManage_Handler(void) { fault_stop(); }
void BusFault_Handler(void) { fault_stop(); }
void UsageFault_Handler(void) { fault_stop(); }
void SVC_Handler(void) {}
void DebugMon_Handler(void) {}
void PendSV_Handler(void) {}

``

## FILE: firmware/bsp\bsp_usart.c
``c
/* USART1 on PA9 (TX) / PA10 (RX) for the HC-05. Interrupt driven ring buffers:
 * writes never block the control code, they drop bytes when the link is slow.
 */
#include "bsp.h"

#define TX_SIZE 1024U   /* powers of two */
#define RX_SIZE 128U

static volatile uint8_t s_tx[TX_SIZE], s_rx[RX_SIZE];
static volatile uint16_t s_tx_head, s_tx_tail, s_rx_head, s_rx_tail;
static uint32_t s_tx_dropped;   /* main-loop context only, like bsp_uart_write() */

void bsp_uart_init(uint32_t baud)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_USART1_CLK_ENABLE();
    g.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &g);

    USART1->CR1 = 0;
    USART1->BRR = (HAL_RCC_GetPCLK2Freq() + baud / 2U) / baud;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    HAL_NVIC_SetPriority(USART1_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

int bsp_uart_getc(void)
{
    if (s_rx_head == s_rx_tail) {
        return -1;
    }
    uint8_t c = s_rx[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1U) & (RX_SIZE - 1U));
    return c;
}

size_t bsp_uart_write(const void *data, size_t len)
{
    const uint8_t *p = data;
    size_t n = 0;

    while (n < len) {
        uint16_t next = (uint16_t)((s_tx_head + 1U) & (TX_SIZE - 1U));
        if (next == s_tx_tail) {
            break;                       /* full: drop the rest */
        }
        s_tx[s_tx_head] = p[n++];
        s_tx_head = next;
    }
    s_tx_dropped += (uint32_t)(len - n);
    if (n > 0U) {
        USART1->CR1 |= USART_CR1_TXEIE;
    }
    return n;
}

uint32_t bsp_uart_tx_dropped(void) { return s_tx_dropped; }

void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;

    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t c = (uint8_t)USART1->DR;   /* reading DR also clears ORE */
        uint16_t next = (uint16_t)((s_rx_head + 1U) & (RX_SIZE - 1U));
        if ((sr & USART_SR_RXNE) && next != s_rx_tail) {
            s_rx[s_rx_head] = c;
            s_rx_head = next;
        }
    }
    if ((sr & USART_SR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        if (s_tx_head != s_tx_tail) {
            USART1->DR = s_tx[s_tx_tail];
            s_tx_tail = (uint16_t)((s_tx_tail + 1U) & (TX_SIZE - 1U));
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

``

## FILE: firmware/bsp\stm32f4xx_hal_conf.h
``c
/**
  ******************************************************************************
  * @file    stm32f4xx_hal_conf_template.h
  * @author  MCD Application Team
  * @brief   HAL configuration template file. 
  *          This file should be copied to the application folder and renamed
  *          to stm32f4xx_hal_conf.h.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2017 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */ 

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __STM32F4xx_HAL_CONF_H
#define __STM32F4xx_HAL_CONF_H

#ifdef __cplusplus
 extern "C" {
#endif

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/

/* ########################## Module Selection ############################## */
/**
  * @brief This is the list of modules to be used in the HAL driver 
  */
#define HAL_MODULE_ENABLED  
#define HAL_ADC_MODULE_ENABLED
/* #define HAL_CAN_MODULE_ENABLED */
/* #define HAL_CAN_LEGACY_MODULE_ENABLED */
/* #define HAL_CRC_MODULE_ENABLED */
/* #define HAL_CEC_MODULE_ENABLED */
/* #define HAL_CRYP_MODULE_ENABLED */
/* #define HAL_DAC_MODULE_ENABLED */
/* #define HAL_DCMI_MODULE_ENABLED */
#define HAL_DMA_MODULE_ENABLED
/* #define HAL_DMA2D_MODULE_ENABLED */
/* #define HAL_ETH_MODULE_ENABLED */
/* #define HAL_ETH_LEGACY_MODULE_ENABLED */
#define HAL_FLASH_MODULE_ENABLED
/* #define HAL_NAND_MODULE_ENABLED */
/* #define HAL_NOR_MODULE_ENABLED */
/* #define HAL_PCCARD_MODULE_ENABLED */
/* #define HAL_SRAM_MODULE_ENABLED */
/* #define HAL_SDRAM_MODULE_ENABLED */
/* #define HAL_HASH_MODULE_ENABLED */
#define HAL_GPIO_MODULE_ENABLED
#define HAL_EXTI_MODULE_ENABLED
#define HAL_I2C_MODULE_ENABLED
/* #define HAL_SMBUS_MODULE_ENABLED */
/* #define HAL_I2S_MODULE_ENABLED */
/* #define HAL_IWDG_MODULE_ENABLED */
/* #define HAL_LTDC_MODULE_ENABLED */
/* #define HAL_DSI_MODULE_ENABLED */
#define HAL_PWR_MODULE_ENABLED
/* #define HAL_QSPI_MODULE_ENABLED */
#define HAL_RCC_MODULE_ENABLED
/* #define HAL_RNG_MODULE_ENABLED */
/* #define HAL_RTC_MODULE_ENABLED */
/* #define HAL_SAI_MODULE_ENABLED */
/* #define HAL_SD_MODULE_ENABLED */
/* #define HAL_SPI_MODULE_ENABLED */
#define HAL_TIM_MODULE_ENABLED
#define HAL_UART_MODULE_ENABLED
/* #define HAL_USART_MODULE_ENABLED */
/* #define HAL_IRDA_MODULE_ENABLED */
/* #define HAL_SMARTCARD_MODULE_ENABLED */
/* #define HAL_WWDG_MODULE_ENABLED */
#define HAL_CORTEX_MODULE_ENABLED
/* #define HAL_PCD_MODULE_ENABLED */
/* #define HAL_HCD_MODULE_ENABLED */
/* #define HAL_FMPI2C_MODULE_ENABLED */
/* #define HAL_FMPSMBUS_MODULE_ENABLED */
/* #define HAL_SPDIFRX_MODULE_ENABLED */
/* #define HAL_DFSDM_MODULE_ENABLED */
/* #define HAL_LPTIM_MODULE_ENABLED */
/* #define HAL_MMC_MODULE_ENABLED */

/* ########################## HSE/HSI Values adaptation ##################### */
/**
  * @brief Adjust the value of External High Speed oscillator (HSE) used in your application.
  *        This value is used by the RCC HAL module to compute the system frequency
  *        (when HSE is used as system clock source, directly or through the PLL).  
  */
#if !defined  (HSE_VALUE) 
  #define HSE_VALUE              25000000U /*!< Value of the External oscillator in Hz */
#endif /* HSE_VALUE */

#if !defined  (HSE_STARTUP_TIMEOUT)
  #define HSE_STARTUP_TIMEOUT    100U      /*!< Time out for HSE start up, in ms */
#endif /* HSE_STARTUP_TIMEOUT */

/**
  * @brief Internal High Speed oscillator (HSI) value.
  *        This value is used by the RCC HAL module to compute the system frequency
  *        (when HSI is used as system clock source, directly or through the PLL). 
  */
#if !defined  (HSI_VALUE)
  #define HSI_VALUE              16000000U /*!< Value of the Internal oscillator in Hz */
#endif /* HSI_VALUE */

/**
  * @brief Internal Low Speed oscillator (LSI) value.
  */
#if !defined  (LSI_VALUE) 
 #define LSI_VALUE               32000U    /*!< LSI Typical Value in Hz */
#endif /* LSI_VALUE */                     /*!< Value of the Internal Low Speed oscillator in Hz
                                                The real value may vary depending on the variations
                                                in voltage and temperature. */
/**
  * @brief External Low Speed oscillator (LSE) value.
  */
#if !defined  (LSE_VALUE)
 #define LSE_VALUE               32768U    /*!< Value of the External Low Speed oscillator in Hz */
#endif /* LSE_VALUE */

#if !defined  (LSE_STARTUP_TIMEOUT)
  #define LSE_STARTUP_TIMEOUT    5000U     /*!< Time out for LSE start up, in ms */
#endif /* LSE_STARTUP_TIMEOUT */

/**
  * @brief External clock source for I2S peripheral
  *        This value is used by the I2S HAL module to compute the I2S clock source 
  *        frequency, this source is inserted directly through I2S_CKIN pad. 
  */
#if !defined  (EXTERNAL_CLOCK_VALUE)
  #define EXTERNAL_CLOCK_VALUE     12288000U /*!< Value of the External oscillator in Hz*/
#endif /* EXTERNAL_CLOCK_VALUE */

/* Tip: To avoid modifying this file each time you need to use different HSE,
   ===  you can define the HSE value in your toolchain compiler preprocessor. */

/* ########################### System Configuration ######################### */
/**
  * @brief This is the HAL system configuration section
  */     
#define  VDD_VALUE                    3300U /*!< Value of VDD in mv */
#define  TICK_INT_PRIORITY            0x0FU /*!< tick interrupt priority */
#define  USE_RTOS                     0U
#define  PREFETCH_ENABLE              1U
#define  INSTRUCTION_CACHE_ENABLE     1U
#define  DATA_CACHE_ENABLE            1U

#define  USE_HAL_ADC_REGISTER_CALLBACKS         0U /* ADC register callback disabled       */
#define  USE_HAL_CAN_REGISTER_CALLBACKS         0U /* CAN register callback disabled       */
#define  USE_HAL_CEC_REGISTER_CALLBACKS         0U /* CEC register callback disabled       */
#define  USE_HAL_CRYP_REGISTER_CALLBACKS        0U /* CRYP register callback disabled      */
#define  USE_HAL_DAC_REGISTER_CALLBACKS         0U /* DAC register callback disabled       */
#define  USE_HAL_DCMI_REGISTER_CALLBACKS        0U /* DCMI register callback disabled      */
#define  USE_HAL_DFSDM_REGISTER_CALLBACKS       0U /* DFSDM register callback disabled     */
#define  USE_HAL_DMA2D_REGISTER_CALLBACKS       0U /* DMA2D register callback disabled     */
#define  USE_HAL_DSI_REGISTER_CALLBACKS         0U /* DSI register callback disabled       */
#define  USE_HAL_ETH_REGISTER_CALLBACKS         0U /* ETH register callback disabled       */
#define  USE_HAL_HASH_REGISTER_CALLBACKS        0U /* HASH register callback disabled      */
#define  USE_HAL_HCD_REGISTER_CALLBACKS         0U /* HCD register callback disabled       */
#define  USE_HAL_I2C_REGISTER_CALLBACKS         0U /* I2C register callback disabled       */
#define  USE_HAL_FMPI2C_REGISTER_CALLBACKS      0U /* FMPI2C register callback disabled    */
#define  USE_HAL_FMPSMBUS_REGISTER_CALLBACKS    0U /* FMPSMBUS register callback disabled  */
#define  USE_HAL_I2S_REGISTER_CALLBACKS         0U /* I2S register callback disabled       */
#define  USE_HAL_IRDA_REGISTER_CALLBACKS        0U /* IRDA register callback disabled      */
#define  USE_HAL_LPTIM_REGISTER_CALLBACKS       0U /* LPTIM register callback disabled     */
#define  USE_HAL_LTDC_REGISTER_CALLBACKS        0U /* LTDC register callback disabled      */
#define  USE_HAL_MMC_REGISTER_CALLBACKS         0U /* MMC register callback disabled       */
#define  USE_HAL_NAND_REGISTER_CALLBACKS        0U /* NAND register callback disabled      */
#define  USE_HAL_NOR_REGISTER_CALLBACKS         0U /* NOR register callback disabled       */
#define  USE_HAL_PCCARD_REGISTER_CALLBACKS      0U /* PCCARD register callback disabled    */
#define  USE_HAL_PCD_REGISTER_CALLBACKS         0U /* PCD register callback disabled       */
#define  USE_HAL_QSPI_REGISTER_CALLBACKS        0U /* QSPI register callback disabled      */
#define  USE_HAL_RNG_REGISTER_CALLBACKS         0U /* RNG register callback disabled       */
#define  USE_HAL_RTC_REGISTER_CALLBACKS         0U /* RTC register callback disabled       */
#define  USE_HAL_SAI_REGISTER_CALLBACKS         0U /* SAI register callback disabled       */
#define  USE_HAL_SD_REGISTER_CALLBACKS          0U /* SD register callback disabled        */
#define  USE_HAL_SMARTCARD_REGISTER_CALLBACKS   0U /* SMARTCARD register callback disabled */
#define  USE_HAL_SDRAM_REGISTER_CALLBACKS       0U /* SDRAM register callback disabled     */
#define  USE_HAL_SRAM_REGISTER_CALLBACKS        0U /* SRAM register callback disabled      */
#define  USE_HAL_SPDIFRX_REGISTER_CALLBACKS     0U /* SPDIFRX register callback disabled   */
#define  USE_HAL_SMBUS_REGISTER_CALLBACKS       0U /* SMBUS register callback disabled     */
#define  USE_HAL_SPI_REGISTER_CALLBACKS         0U /* SPI register callback disabled       */
#define  USE_HAL_TIM_REGISTER_CALLBACKS         0U /* TIM register callback disabled       */
#define  USE_HAL_UART_REGISTER_CALLBACKS        0U /* UART register callback disabled      */
#define  USE_HAL_USART_REGISTER_CALLBACKS       0U /* USART register callback disabled     */
#define  USE_HAL_WWDG_REGISTER_CALLBACKS        0U /* WWDG register callback disabled      */

/* ########################## Assert Selection ############################## */
/**
  * @brief Uncomment the line below to expanse the "assert_param" macro in the 
  *        HAL drivers code
  */
/* #define USE_FULL_ASSERT    1U */

/* ################## Ethernet peripheral configuration ##################### */

/* Section 1 : Ethernet peripheral configuration */

/* MAC ADDRESS: MAC_ADDR0:MAC_ADDR1:MAC_ADDR2:MAC_ADDR3:MAC_ADDR4:MAC_ADDR5 */
#define MAC_ADDR0   2U
#define MAC_ADDR1   0U
#define MAC_ADDR2   0U
#define MAC_ADDR3   0U
#define MAC_ADDR4   0U
#define MAC_ADDR5   0U

/* Definition of the Ethernet driver buffers size and count */   
#define ETH_RX_BUF_SIZE                1528U               /* ETH Max buffer size for receive       */
#define ETH_TX_BUF_SIZE                1528U               /* ETH Max buffer size for transmit      */
#define ETH_RXBUFNB                    4U                  /* 4 Rx buffers of size ETH_RX_BUF_SIZE  */
#define ETH_TXBUFNB                    4U                  /* 4 Tx buffers of size ETH_TX_BUF_SIZE  */

/* Section 2: PHY configuration section */

/* DP83848 PHY Address*/ 
#define DP83848_PHY_ADDRESS             0x01U
/* PHY Reset delay these values are based on a 1 ms Systick interrupt*/ 
#define PHY_RESET_DELAY                 0x000000FFU
/* PHY Configuration delay */
#define PHY_CONFIG_DELAY                0x00000FFFU

#define PHY_READ_TO                     0x0000FFFFU
#define PHY_WRITE_TO                    0x0000FFFFU

/* Section 3: Common PHY Registers */

#define PHY_BCR                         ((uint16_t)0x0000)  /*!< Transceiver Basic Control Register   */
#define PHY_BSR                         ((uint16_t)0x0001)  /*!< Transceiver Basic Status Register    */
 
#define PHY_RESET                       ((uint16_t)0x8000)  /*!< PHY Reset */
#define PHY_LOOPBACK                    ((uint16_t)0x4000)  /*!< Select loop-back mode */
#define PHY_FULLDUPLEX_100M             ((uint16_t)0x2100)  /*!< Set the full-duplex mode at 100 Mb/s */
#define PHY_HALFDUPLEX_100M             ((uint16_t)0x2000)  /*!< Set the half-duplex mode at 100 Mb/s */
#define PHY_FULLDUPLEX_10M              ((uint16_t)0x0100)  /*!< Set the full-duplex mode at 10 Mb/s  */
#define PHY_HALFDUPLEX_10M              ((uint16_t)0x0000)  /*!< Set the half-duplex mode at 10 Mb/s  */
#define PHY_AUTONEGOTIATION             ((uint16_t)0x1000)  /*!< Enable auto-negotiation function     */
#define PHY_RESTART_AUTONEGOTIATION     ((uint16_t)0x0200)  /*!< Restart auto-negotiation function    */
#define PHY_POWERDOWN                   ((uint16_t)0x0800)  /*!< Select the power down mode           */
#define PHY_ISOLATE                     ((uint16_t)0x0400)  /*!< Isolate PHY from MII                 */

#define PHY_AUTONEGO_COMPLETE           ((uint16_t)0x0020)  /*!< Auto-Negotiation process completed   */
#define PHY_LINKED_STATUS               ((uint16_t)0x0004)  /*!< Valid link established               */
#define PHY_JABBER_DETECTION            ((uint16_t)0x0002)  /*!< Jabber condition detected            */
  
/* Section 4: Extended PHY Registers */

#define PHY_SR                          ((uint16_t)0x0010)  /*!< PHY status register Offset                      */
#define PHY_MICR                        ((uint16_t)0x0011)  /*!< MII Interrupt Control Register                  */
#define PHY_MISR                        ((uint16_t)0x0012)  /*!< MII Interrupt Status and Misc. Control Register */
 
#define PHY_LINK_STATUS                 ((uint16_t)0x0001)  /*!< PHY Link mask                                   */
#define PHY_SPEED_STATUS                ((uint16_t)0x0002)  /*!< PHY Speed mask                                  */
#define PHY_DUPLEX_STATUS               ((uint16_t)0x0004)  /*!< PHY Duplex mask                                 */

#define PHY_MICR_INT_EN                 ((uint16_t)0x0002)  /*!< PHY Enable interrupts                           */
#define PHY_MICR_INT_OE                 ((uint16_t)0x0001)  /*!< PHY Enable output interrupt events              */

#define PHY_MISR_LINK_INT_EN            ((uint16_t)0x0020)  /*!< Enable Interrupt on change of link status       */
#define PHY_LINK_INTERRUPT              ((uint16_t)0x2000)  /*!< PHY link status interrupt mask                  */

/* ################## SPI peripheral configuration ########################## */

/* CRC FEATURE: Use to activate CRC feature inside HAL SPI Driver
* Activated: CRC code is present inside driver
* Deactivated: CRC code cleaned from driver
*/

#define USE_SPI_CRC                     1U

/* Includes ------------------------------------------------------------------*/
/**
  * @brief Include module's header file 
  */

#ifdef HAL_RCC_MODULE_ENABLED
  #include "stm32f4xx_hal_rcc.h"
#endif /* HAL_RCC_MODULE_ENABLED */

#ifdef HAL_GPIO_MODULE_ENABLED
  #include "stm32f4xx_hal_gpio.h"
#endif /* HAL_GPIO_MODULE_ENABLED */

#ifdef HAL_EXTI_MODULE_ENABLED
  #include "stm32f4xx_hal_exti.h"
#endif /* HAL_EXTI_MODULE_ENABLED */

#ifdef HAL_DMA_MODULE_ENABLED
  #include "stm32f4xx_hal_dma.h"
#endif /* HAL_DMA_MODULE_ENABLED */
   
#ifdef HAL_CORTEX_MODULE_ENABLED
  #include "stm32f4xx_hal_cortex.h"
#endif /* HAL_CORTEX_MODULE_ENABLED */

#ifdef HAL_ADC_MODULE_ENABLED
  #include "stm32f4xx_hal_adc.h"
#endif /* HAL_ADC_MODULE_ENABLED */

#ifdef HAL_CAN_MODULE_ENABLED
  #include "stm32f4xx_hal_can.h"
#endif /* HAL_CAN_MODULE_ENABLED */

#ifdef HAL_CAN_LEGACY_MODULE_ENABLED
  #include "stm32f4xx_hal_can_legacy.h"
#endif /* HAL_CAN_LEGACY_MODULE_ENABLED */

#ifdef HAL_CRC_MODULE_ENABLED
  #include "stm32f4xx_hal_crc.h"
#endif /* HAL_CRC_MODULE_ENABLED */

#ifdef HAL_CRYP_MODULE_ENABLED
  #include "stm32f4xx_hal_cryp.h" 
#endif /* HAL_CRYP_MODULE_ENABLED */

#ifdef HAL_DMA2D_MODULE_ENABLED
  #include "stm32f4xx_hal_dma2d.h"
#endif /* HAL_DMA2D_MODULE_ENABLED */

#ifdef HAL_DAC_MODULE_ENABLED
  #include "stm32f4xx_hal_dac.h"
#endif /* HAL_DAC_MODULE_ENABLED */

#ifdef HAL_DCMI_MODULE_ENABLED
  #include "stm32f4xx_hal_dcmi.h"
#endif /* HAL_DCMI_MODULE_ENABLED */

#ifdef HAL_ETH_MODULE_ENABLED
  #include "stm32f4xx_hal_eth.h"
#endif /* HAL_ETH_MODULE_ENABLED */

#ifdef HAL_ETH_LEGACY_MODULE_ENABLED
  #include "stm32f4xx_hal_eth_legacy.h"
#endif /* HAL_ETH_LEGACY_MODULE_ENABLED */

#ifdef HAL_FLASH_MODULE_ENABLED
  #include "stm32f4xx_hal_flash.h"
#endif /* HAL_FLASH_MODULE_ENABLED */
 
#ifdef HAL_SRAM_MODULE_ENABLED
  #include "stm32f4xx_hal_sram.h"
#endif /* HAL_SRAM_MODULE_ENABLED */

#ifdef HAL_NOR_MODULE_ENABLED
  #include "stm32f4xx_hal_nor.h"
#endif /* HAL_NOR_MODULE_ENABLED */

#ifdef HAL_NAND_MODULE_ENABLED
  #include "stm32f4xx_hal_nand.h"
#endif /* HAL_NAND_MODULE_ENABLED */

#ifdef HAL_PCCARD_MODULE_ENABLED
  #include "stm32f4xx_hal_pccard.h"
#endif /* HAL_PCCARD_MODULE_ENABLED */ 
  
#ifdef HAL_SDRAM_MODULE_ENABLED
  #include "stm32f4xx_hal_sdram.h"
#endif /* HAL_SDRAM_MODULE_ENABLED */

#ifdef HAL_HASH_MODULE_ENABLED
 #include "stm32f4xx_hal_hash.h"
#endif /* HAL_HASH_MODULE_ENABLED */

#ifdef HAL_I2C_MODULE_ENABLED
 #include "stm32f4xx_hal_i2c.h"
#endif /* HAL_I2C_MODULE_ENABLED */

#ifdef HAL_SMBUS_MODULE_ENABLED
 #include "stm32f4xx_hal_smbus.h"
#endif /* HAL_SMBUS_MODULE_ENABLED */

#ifdef HAL_I2S_MODULE_ENABLED
 #include "stm32f4xx_hal_i2s.h"
#endif /* HAL_I2S_MODULE_ENABLED */

#ifdef HAL_IWDG_MODULE_ENABLED
 #include "stm32f4xx_hal_iwdg.h"
#endif /* HAL_IWDG_MODULE_ENABLED */

#ifdef HAL_LTDC_MODULE_ENABLED
 #include "stm32f4xx_hal_ltdc.h"
#endif /* HAL_LTDC_MODULE_ENABLED */

#ifdef HAL_PWR_MODULE_ENABLED
 #include "stm32f4xx_hal_pwr.h"
#endif /* HAL_PWR_MODULE_ENABLED */

#ifdef HAL_RNG_MODULE_ENABLED
 #include "stm32f4xx_hal_rng.h"
#endif /* HAL_RNG_MODULE_ENABLED */

#ifdef HAL_RTC_MODULE_ENABLED
 #include "stm32f4xx_hal_rtc.h"
#endif /* HAL_RTC_MODULE_ENABLED */

#ifdef HAL_SAI_MODULE_ENABLED
 #include "stm32f4xx_hal_sai.h"
#endif /* HAL_SAI_MODULE_ENABLED */

#ifdef HAL_SD_MODULE_ENABLED
 #include "stm32f4xx_hal_sd.h"
#endif /* HAL_SD_MODULE_ENABLED */

#ifdef HAL_SPI_MODULE_ENABLED
 #include "stm32f4xx_hal_spi.h"
#endif /* HAL_SPI_MODULE_ENABLED */

#ifdef HAL_TIM_MODULE_ENABLED
 #include "stm32f4xx_hal_tim.h"
#endif /* HAL_TIM_MODULE_ENABLED */

#ifdef HAL_UART_MODULE_ENABLED
 #include "stm32f4xx_hal_uart.h"
#endif /* HAL_UART_MODULE_ENABLED */

#ifdef HAL_USART_MODULE_ENABLED
 #include "stm32f4xx_hal_usart.h"
#endif /* HAL_USART_MODULE_ENABLED */

#ifdef HAL_IRDA_MODULE_ENABLED
 #include "stm32f4xx_hal_irda.h"
#endif /* HAL_IRDA_MODULE_ENABLED */

#ifdef HAL_SMARTCARD_MODULE_ENABLED
 #include "stm32f4xx_hal_smartcard.h"
#endif /* HAL_SMARTCARD_MODULE_ENABLED */

#ifdef HAL_WWDG_MODULE_ENABLED
 #include "stm32f4xx_hal_wwdg.h"
#endif /* HAL_WWDG_MODULE_ENABLED */

#ifdef HAL_PCD_MODULE_ENABLED
 #include "stm32f4xx_hal_pcd.h"
#endif /* HAL_PCD_MODULE_ENABLED */

#ifdef HAL_HCD_MODULE_ENABLED
 #include "stm32f4xx_hal_hcd.h"
#endif /* HAL_HCD_MODULE_ENABLED */
   
#ifdef HAL_DSI_MODULE_ENABLED
 #include "stm32f4xx_hal_dsi.h"
#endif /* HAL_DSI_MODULE_ENABLED */

#ifdef HAL_QSPI_MODULE_ENABLED
 #include "stm32f4xx_hal_qspi.h"
#endif /* HAL_QSPI_MODULE_ENABLED */

#ifdef HAL_CEC_MODULE_ENABLED
 #include "stm32f4xx_hal_cec.h"
#endif /* HAL_CEC_MODULE_ENABLED */

#ifdef HAL_FMPI2C_MODULE_ENABLED
 #include "stm32f4xx_hal_fmpi2c.h"
#endif /* HAL_FMPI2C_MODULE_ENABLED */

#ifdef HAL_FMPSMBUS_MODULE_ENABLED
 #include "stm32f4xx_hal_fmpsmbus.h"
#endif /* HAL_FMPSMBUS_MODULE_ENABLED */

#ifdef HAL_SPDIFRX_MODULE_ENABLED
 #include "stm32f4xx_hal_spdifrx.h"
#endif /* HAL_SPDIFRX_MODULE_ENABLED */

#ifdef HAL_DFSDM_MODULE_ENABLED
 #include "stm32f4xx_hal_dfsdm.h"
#endif /* HAL_DFSDM_MODULE_ENABLED */

#ifdef HAL_LPTIM_MODULE_ENABLED
 #include "stm32f4xx_hal_lptim.h"
#endif /* HAL_LPTIM_MODULE_ENABLED */

#ifdef HAL_MMC_MODULE_ENABLED
 #include "stm32f4xx_hal_mmc.h"
#endif /* HAL_MMC_MODULE_ENABLED */

/* Exported macro ------------------------------------------------------------*/
#ifdef  USE_FULL_ASSERT
/**
  * @brief  The assert_param macro is used for function's parameters check.
  * @param  expr If expr is false, it calls assert_failed function
  *         which reports the name of the source file and the source
  *         line number of the call that failed. 
  *         If expr is true, it returns no value.
  * @retval None
  */
  #define assert_param(expr) ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))
/* Exported functions ------------------------------------------------------- */
  void assert_failed(uint8_t* file, uint32_t line);
#else
  #define assert_param(expr) ((void)0U)
#endif /* USE_FULL_ASSERT */


#ifdef __cplusplus
}
#endif

#endif /* __STM32F4xx_HAL_CONF_H */
 



``

## FILE: firmware/bsp\syscalls.c
``c
/* Minimal newlib stubs: the firmware has no file I/O and formats text with
 * its own fmt.c, but the C library still references these symbols. */
#include <errno.h>
#include <stddef.h>
#include <sys/stat.h>

int _close(int fd) { (void)fd; return -1; }
int _lseek(int fd, int offset, int whence) { (void)fd; (void)offset; (void)whence; return 0; }
int _read(int fd, char *buf, int len) { (void)fd; (void)buf; (void)len; return 0; }
int _write(int fd, const char *buf, int len) { (void)fd; (void)buf; return len; }
int _fstat(int fd, struct stat *st) { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _isatty(int fd) { (void)fd; return 1; }
int _getpid(void) { return 1; }
int _kill(int pid, int sig) { (void)pid; (void)sig; errno = EINVAL; return -1; }

/* No heap. Nothing in the firmware allocates; should a library path ever try,
 * malloc() gets NULL here instead of quietly growing toward the stack. */
void *_sbrk(ptrdiff_t incr)
{
    (void)incr;
    errno = ENOMEM;
    return (void *)-1;
}

``

## FILE: firmware/control\motor_pid.c
``c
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

``

## FILE: firmware/control\motor_pid.h
``c
/* Independent wheel speed loops: feed-forward + PI, output as PWM duty. */
#ifndef MOTOR_PID_H
#define MOTOR_PID_H

typedef struct {
    float integral;    /* volts */
    float last_duty;   /* for slew-rate limiting (voltage surge protection) */
    float last_target; /* sign of the last active target: reversal detection */
} motor_pid_t;

void  motor_pid_reset(motor_pid_t *pid);
/* target/measured in cm/s; returns duty in -1..+1 for the given battery voltage. */
float motor_pid_step(motor_pid_t *pid, float target, float measured, float vbat, float dt);

#endif

``

## FILE: firmware/control\odometry.c
``c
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
    __disable_irq();
    s_pose = *pose;
    s_gyro_w = 0.0f;
    __enable_irq();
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
    __disable_irq();
    s_pose.th = wrap_pi(s_pose.th + d_theta_rad);
    __enable_irq();
}

void odom_set_gyro_rate(float gyro_z_rads)
{
    s_gyro_w = gyro_z_rads;
}

void odom_get(pose_t *out)
{
    __disable_irq();
    *out = s_pose;
    __enable_irq();
}

``

## FILE: firmware/control\odometry.h
``c
/* Dead reckoning: distance from the wheel encoders, heading from the gyro
 * (encoder heading is the fallback when the IMU is missing).
 * Frame: cm, heading CCW from +X. The origin is wherever odom_reset() put it -
 * for a run that is the car's own position when it starts (see golden_path.h).
 */
#ifndef ODOMETRY_H
#define ODOMETRY_H

#include <stdbool.h>

typedef struct {
    float x, y, th;
} pose_t;

void odom_reset(const pose_t *pose);
void odom_use_gyro(bool on);
void odom_update_wheels(float d_left_cm, float d_right_cm);   /* 1 kHz ISR */
void odom_add_gyro(float d_theta_rad);                        /* main loop */
void odom_set_gyro_rate(float gyro_z_rads);                   /* feed latest yaw rate for slip check */
void odom_get(pose_t *out);

float wrap_pi(float a);

#endif

``

## FILE: firmware/control\params.c
``c
#include "params.h"

#include <stddef.h>

#include "robot_config.h"

typedef struct {
    const char *name;
    size_t offset;
    float def, lo, hi;
} param_def_t;

#define P(name, field, def, lo, hi) { name, offsetof(params_t, field), def, lo, hi }

/* Ranges reject typos, not bad tuning: they bound what the hardware can take. */
static const param_def_t k_defs[] = {
    P("KV",        pid_kv,           PID_KV_V_PER_CMS,         0.0f,  0.5f),
    P("KS",        pid_ks,           PID_KS_V,                 0.0f,  3.0f),
    P("KP",        pid_kp,           PID_KP_V_PER_CMS,         0.0f,  1.0f),
    P("KI",        pid_ki,           PID_KI_V_PER_CM,          0.0f,  10.0f),
    P("SLEW",      slew_duty,        MOTOR_SLEW_RATE_DUTY_MAX, 0.01f, 2.0f),
    P("CRUISE",    cruise_cms,       CRUISE_SPEED_CMS,         0.0f,  80.0f),
    P("ACCEL",     accel_cms2,       ACCEL_CMS2,               1.0f,  500.0f),
    P("DECEL",     decel_cms2,       DECEL_CMS2,               1.0f,  500.0f),
    P("LA_MIN",    la_min_cm,        LOOKAHEAD_MIN_CM,         2.0f,  30.0f),
    P("LA_MAX",    la_max_cm,        LOOKAHEAD_MAX_CM,         2.0f,  30.0f),
    P("LA_KV",     la_kv_s,          LOOKAHEAD_KV_S,           0.0f,  2.0f),
    P("OMEGA_MAX", omega_max_rads,   OMEGA_MAX_RADS,           0.1f,  10.0f),
    P("ALAT",      a_lat_cms2,       A_LAT_MAX_CMS2,           50.0f, 1000.0f),
    P("XTEK",      xte_k,            PP_XTE_GAIN,              0.0f,  1.5f),
    P("MAN_V",     manual_speed_cms, MANUAL_SPEED_CMS,         0.0f,  80.0f),
    P("MAN_W",     manual_turn_rads, MANUAL_TURN_RADS,         0.0f,  10.0f),
};

#define N_PARAMS ((uint8_t)(sizeof k_defs / sizeof k_defs[0]))

static params_t s_buf[2];
static volatile uint8_t s_active;   /* 0 or 1: which buffer is published */
static bool s_loaded;

static bool streq_ci(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 'a' + 'A') : *a;
        char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 'a' + 'A') : *b;
        if (ca != cb) {
            return false;
        }
    }
    return *a == *b;
}

static int find(const char *name)
{
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        if (streq_ci(name, k_defs[i].name)) {
            return i;
        }
    }
    return -1;
}

const params_t *params(void)
{
    if (!s_loaded) {
        params_reset();
    }
    return &s_buf[s_active];
}

/* Copy the live set into the shadow buffer, change one field there, then
 * publish with a single byte store. The ISR only ever reads the published
 * buffer, so it never sees a half-written value and never blocks. */
void params_snapshot(params_t *out)
{
    if (!s_loaded) {
        params_reset();
    }
    uint8_t i = s_active;            /* atomic byte load */
    *out = s_buf[i];                 /* the writer only touches the other buffer */
}

void params_reset(void)
{
    uint8_t inact = (uint8_t)(s_active ^ 1U);
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        *((float *)((char *)&s_buf[inact] + k_defs[i].offset)) = k_defs[i].def;
    }
    s_active = inact;
    /* Also populate the other buffer so both match initially */
    uint8_t other = (uint8_t)(inact ^ 1U);
    s_buf[other] = s_buf[inact];
    s_loaded = true;
}

bool params_set(const char *name, float value)
{
    int i = find(name);

    (void)params();
    /* NaN fails both comparisons, so it is rejected too. */
    if (i < 0 || !(value >= k_defs[i].lo && value <= k_defs[i].hi)) {
        return false;
    }
    uint8_t inact = (uint8_t)(s_active ^ 1U);
    s_buf[inact] = s_buf[s_active];
    *((float *)((char *)&s_buf[inact] + k_defs[i].offset)) = value;
    s_active = inact;                /* publish */
    return true;
}

bool params_get(const char *name, float *out)
{
    int i = find(name);
    if (i < 0) {
        return false;
    }
    (void)params();
    *out = *(float *)((char *)&s_buf[s_active] + k_defs[i].offset);
    return true;
}

bool params_range(const char *name, float *lo, float *hi)
{
    int i = find(name);

    if (i < 0) {
        return false;
    }
    *lo = k_defs[i].lo;
    *hi = k_defs[i].hi;
    return true;
}

uint8_t params_count(void) { return N_PARAMS; }
const char *params_name(uint8_t index) { return index < N_PARAMS ? k_defs[index].name : ""; }
float params_value(uint8_t index)
{
    (void)params();
    return index < N_PARAMS ? *(float *)((char *)&s_buf[s_active] + k_defs[index].offset) : 0.0f;
}

``

## FILE: firmware/control\params.h
``c
/* Run-time tunable parameters.
 *
 * Defaults come from robot_config.h; the ground station changes them over the
 * link ($SET) without reflashing. RAM only: a reset restores the defaults.
 *
 * Writer: the main loop, through params_set(). Readers: any context,
 * including the 1 kHz ISR. Every field is one aligned 32-bit float, so each
 * read and write is a single atomic access on the Cortex-M4.
 */
#ifndef PARAMS_H
#define PARAMS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pid_kv, pid_ks, pid_kp, pid_ki;   /* wheel speed loop */
    float slew_duty;                        /* max duty change per speed-loop step */
    float cruise_cms, accel_cms2, decel_cms2;
    float la_min_cm, la_max_cm, la_kv_s;    /* adaptive pure-pursuit lookahead */
    float omega_max_rads;
    float a_lat_cms2;                       /* lateral accel limit: v_corner = sqrt(a_lat * R) */
    float xte_k;                            /* cross-track pull-in gain, 0 = plain pure pursuit */
    float manual_speed_cms, manual_turn_rads;
} params_t;

const params_t *params(void);
void params_snapshot(params_t *out);   /* consistent copy, safe to call from the ISR */
void params_reset(void);                            /* back to robot_config.h */
bool params_set(const char *name, float value);     /* false: unknown name or out of range */
bool params_get(const char *name, float *value);    /* false: unknown name */
bool params_range(const char *name, float *lo, float *hi);

uint8_t     params_count(void);
const char *params_name(uint8_t index);
float       params_value(uint8_t index);

#endif

``

## FILE: firmware/control\pure_pursuit.c
``c
#include "pure_pursuit.h"

#include <math.h>

#include "params.h"

#define SEARCH_BACK_CM    12.0f   /* room to re-acquire after a guard back-off */
#define SEARCH_AHEAD_CM   25.0f
#define DONE_TOLERANCE_CM 1.0f
#define KAPPA_MAX_1CM     2.0f    /* sanity cap: never command a radius under 0.5 cm */
#define V_FLOOR_CMS       10.0f   /* clamp speed: below this the wheel loop owns the turn */

void pure_pursuit_update(pure_pursuit_t *pp, const pose_t *pose, float lookahead_cm,
                         float v_cms, pure_pursuit_out_t *out)
{
    const path_t *path = pp->path;
    float length = path_length_cm(path);
    float tx, ty;
    params_t ps;

    params_snapshot(&ps);

    pp->s = path_project(path, pose->x, pose->y, pp->s - SEARCH_BACK_CM, pp->s + SEARCH_AHEAD_CM, &out->cross_track);

    /* Signed cross-track (cm, + = robot left of the path) from the path
     * tangent at the projection point. */
    float px, py;
    path_point_at(path, pp->s, &px, &py);
    float thp = path_heading_at(path, pp->s);
    float e_signed = -(pose->x - px) * sinf(thp) + (pose->y - py) * cosf(thp);
    out->xte_signed = e_signed;
    out->cross_track = fabsf(e_signed);

    /* Lookahead point; past the end, keep aiming along the final tangent so
     * the robot drives straight through the finish instead of hooking. */
    float s_target = pp->s + lookahead_cm;
    if (s_target <= length) {
        path_point_at(path, s_target, &tx, &ty);
    } else {
        float th = path_heading_at(path, length);
        path_point_at(path, length, &tx, &ty);
        tx += (s_target - length) * cosf(th);
        ty += (s_target - length) * sinf(th);
    }

    float dx = tx - pose->x, dy = ty - pose->y;
    float c = cosf(pose->th), s = sinf(pose->th);
    float xl = c * dx + s * dy;
    float yl = -s * dx + c * dy;
    float d2 = xl * xl + yl * yl;

    /* Cross-track feedback: pull the aim point toward the path by XTEK * e.
     * Running wide out of a fast corner means the car sits outside the path,
     * so e pushes the aim point back inside and the car cuts in. On a
     * straight this is equivalent to shrinking the lookahead by
     * sqrt(1 + XTEK). XTEK = 0 restores plain pure pursuit. NaN propagates
     * into d2, fails the d2 > 1 test and yields zero curvature. */
    float kappa = 0.0f;
    if (d2 > 1.0f) {
        kappa = 2.0f * (yl - ps.xte_k * e_signed) / d2;
    }

    /* Lateral acceleration cap: the commanded curvature may never demand
     * more than a_lat = v^2 * kappa at the current speed, so the steering
     * stays inside what the tyres and the wheel-speed loops can follow. */
    float v_ref = v_cms > V_FLOOR_CMS ? v_cms : V_FLOOR_CMS;
    float k_max = KAPPA_MAX_1CM;
    if (ps.a_lat_cms2 > 1.0f) {
        float k_lat = ps.a_lat_cms2 / (v_ref * v_ref);

        if (k_lat < k_max) {
            k_max = k_lat;
        }
    }
    if (!(kappa == kappa)) {
        kappa = 0.0f;
    } else if (kappa > k_max) {
        kappa = k_max;
    } else if (kappa < -k_max) {
        kappa = -k_max;
    }

    out->curvature = kappa;
    out->heading_err = atan2f(yl, xl);
    out->s = pp->s;
    out->remaining = length - pp->s;
    out->done = out->remaining <= DONE_TOLERANCE_CM;
}

``

## FILE: firmware/control\pure_pursuit.h
``c
/* Pure-pursuit path tracker. */
#ifndef PURE_PURSUIT_H
#define PURE_PURSUIT_H

#include <stdbool.h>

#include "odometry.h"
#include "golden_path.h"

typedef struct {
    const path_t *path;
    float s;              /* arc length of the robot's projection on the path, cm */
} pure_pursuit_t;

typedef struct {
    float curvature;      /* 1/cm, positive = turn left */
    float heading_err;    /* bearing of the lookahead point in the robot frame, rad */
    float cross_track;    /* distance from the path, cm (>= 0) */
    float xte_signed;     /* signed cross-track, cm: + = robot left of the path */
    float s;
    float remaining;      /* cm to the end of the path */
    bool  done;
} pure_pursuit_out_t;

/* v_cms is the currently commanded speed: the commanded curvature is clamped
 * so that v^2 * curvature never exceeds the lateral acceleration limit. */
void pure_pursuit_update(pure_pursuit_t *pp, const pose_t *pose, float lookahead_cm,
                         float v_cms, pure_pursuit_out_t *out);

#endif

``

## FILE: firmware/control\safety_guard.c
``c
#include "safety_guard.h"

#include "bsp.h"
#include "drv8833.h"
#include "itr1502.h"
#include "robot_config.h"

typedef enum {
    SG_CLEAR = 0,
    SG_LINE_PENDING,    /* ISR braked; waiting for the 1 kHz confirmation */
    SG_LINE_BRAKE,
    SG_LINE_BACKOFF,
    SG_LINE_PIVOT,
    SG_LINE_GAVE_UP,
    SG_TOF_HALT,
    SG_TOF_BACKOFF,
    SG_TOF_GAVE_UP,
} sg_state_t;

/* Ownership: s_state and the counters below are written only by the 1 kHz
 * tick (or by main-loop calls inside a critical section). The ADC ISR runs at
 * a higher priority and may preempt the tick mid-switch, so it never touches
 * s_state: it brakes and raises s_line_latch, which the tick consumes. */
static volatile sg_state_t s_state;
static volatile bool s_line_latch;
static volatile bool s_line_armed, s_tof_armed;
static volatile bool s_tof_blocked;
static uint16_t s_timer_ms;
static uint8_t s_confirm, s_clear;
static bool s_hit_left, s_hit_right;
static uint8_t s_line_retries;
static uint8_t s_tof_streak, s_tof_retries;
static volatile uint16_t s_line_events, s_tof_events;

static const uint16_t k_halt_mm[TOF_COUNT] = TOF_HALT_MM;
static bool s_unknown_close[TOF_COUNT];

static void enter(sg_state_t st)
{
    s_state = st;
    s_timer_ms = 0;
}

void safety_guard_init(void)
{
    s_line_armed = s_tof_armed = false;
    safety_guard_reset();
}

/* Main loop: masked so the tick never sees a half-reset guard. */
void safety_guard_reset(void)
{
    uint32_t pm = bsp_irq_save();
    s_state = SG_CLEAR;
    s_line_latch = false;
    s_timer_ms = 0;
    s_confirm = s_clear = 0;
    s_line_retries = 0;
    s_tof_blocked = false;
    s_tof_streak = s_tof_retries = 0;
    s_line_events = s_tof_events = 0;
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        s_unknown_close[i] = false;
    }
    bsp_irq_restore(pm);
}

/* Main loop: masked because arming read-modify-writes ADC1->CR1, which the
 * ADC ISR and the tick also write. */
void safety_guard_arm(bool line, bool tof)
{
    uint32_t pm = bsp_irq_save();
    s_tof_armed = tof;
    if (line != s_line_armed) {
        s_line_armed = line;
        itr1502_irq_arm(line);
    }
    bsp_irq_restore(pm);
}

/* Highest-priority interrupt: stop the wheels first, decide later. */
void safety_guard_line_irq(void)
{
    if (!s_line_armed) {
        return;
    }
    drv8833_brake();
    s_line_latch = true;
}

void safety_guard_tick_1khz(bool left_on_tape, bool right_on_tape)
{
    /* The watchdog is one-shot: the ADC handler clears AWDIE. Re-arm it in
     * every state, otherwise the tape reflex stays blind for the whole
     * BRAKE + BACKOFF + PIVOT episode (~350 ms). */
    if (s_line_armed) {
        itr1502_irq_arm(true);
    }

    bool tape = left_on_tape || right_on_tape;

    if (s_line_latch) {
        /* A second ISR hit before this clear is the same tape event. */
        s_line_latch = false;
        if (s_state == SG_CLEAR || s_state == SG_TOF_HALT) {
            s_confirm = s_clear = 0;
            enter(SG_LINE_PENDING);
        }
    }

    switch (s_state) {
    case SG_CLEAR:
        if (s_line_armed && tape) {
            /* The watchdog interrupt normally gets here first; this catches
             * a tape that was already under the sensor when it was armed. */
            s_confirm = s_clear = 0;
            enter(SG_LINE_PENDING);
        } else {
            if (s_tof_armed && s_tof_blocked) {
                s_tof_events++;
                enter(SG_TOF_HALT);
            }
        }
        break;

    case SG_LINE_PENDING:
        if (tape) {
            s_clear = 0;
            if (++s_confirm >= LINE_CONFIRM_SAMPLES) {
                s_hit_left = left_on_tape;
                s_hit_right = right_on_tape;
                s_line_events++;
                enter(SG_LINE_BRAKE);
            }
        } else {
            s_confirm = 0;
            if (++s_clear >= LINE_CONFIRM_SAMPLES) {     /* glitch: release */
                enter(SG_CLEAR);
            }
        }
        break;

    case SG_LINE_BRAKE:
        s_hit_left = s_hit_left || left_on_tape;
        s_hit_right = s_hit_right || right_on_tape;
        if (++s_timer_ms >= GUARD_BRAKE_MS) {
            enter(SG_LINE_BACKOFF);
        }
        break;

    case SG_LINE_BACKOFF:
        if (++s_timer_ms >= GUARD_BACKOFF_MS) {
            /* Both sensors on tape: the nose is square to the line, a
             * straight back-off is all that is safe. */
            enter((s_hit_left && s_hit_right) ? SG_CLEAR : SG_LINE_PIVOT);
        }
        break;

    case SG_LINE_PIVOT:
        if (++s_timer_ms >= GUARD_PIVOT_MS) {
            /* The guard must not loop forever on the same tape: count the
             * retries and hand the car back to the operator. */
            if (s_line_retries >= GUARD_LINE_MAX_RETRIES) {
                s_line_retries++;
                enter(SG_LINE_GAVE_UP);
            } else {
                s_line_retries++;
                enter(SG_CLEAR);
            }
        }
        break;

    case SG_TOF_HALT:
        if (!s_tof_blocked || !s_tof_armed) {
            enter(SG_CLEAR);
        } else if (++s_timer_ms >= GUARD_TOF_BLOCK_MS) {
            if (s_tof_retries >= GUARD_TOF_MAX_RETRIES) {
                enter(SG_TOF_GAVE_UP);
            } else {
                s_tof_retries++;
                enter(SG_TOF_BACKOFF);
            }
        }
        break;

    case SG_TOF_BACKOFF:
        if (++s_timer_ms >= GUARD_BACKOFF_MS) {
            enter(SG_CLEAR);
        }
        break;

    case SG_LINE_GAVE_UP:
    case SG_TOF_GAVE_UP:
    default:
        break;
    }
}

bool safety_guard_brake_pending(void) { return s_state == SG_LINE_PENDING || s_line_latch; }

guard_cmd_t safety_guard_command(float *v_left, float *v_right)
{
    switch (s_state) {
    case SG_CLEAR:
        return GUARD_CMD_NONE;

    case SG_LINE_BACKOFF:
        /* Reverse, slower on the side that touched the tape so the nose
         * already swings away from it. */
        *v_left = -GUARD_BACKOFF_CMS * ((s_hit_left && !s_hit_right) ? 0.5f : 1.0f);
        *v_right = -GUARD_BACKOFF_CMS * ((s_hit_right && !s_hit_left) ? 0.5f : 1.0f);
        return GUARD_CMD_VELOCITY;

    case SG_LINE_PIVOT:
        /* Tape on the left: turn right (clockwise), and vice versa. */
        *v_left = s_hit_left ? GUARD_PIVOT_CMS : -GUARD_PIVOT_CMS;
        *v_right = -*v_left;
        return GUARD_CMD_VELOCITY;

    case SG_TOF_BACKOFF:
        *v_left = *v_right = -GUARD_BACKOFF_CMS;
        return GUARD_CMD_VELOCITY;

    default:
        return GUARD_CMD_BRAKE;
    }
}

void safety_guard_tof_unknown(uint8_t sensor, bool close)
{
    if (sensor < TOF_COUNT) {
        s_unknown_close[sensor] = close;
    }
}

void safety_guard_tof_update(const uint16_t range_mm[], uint8_t count)
{
    bool close = false, all_clear = true;

    for (uint8_t i = 0; i < count && i < TOF_COUNT; i++) {
        if (range_mm[i] < k_halt_mm[i] || s_unknown_close[i]) {
            close = true;
        }
        if (range_mm[i] < k_halt_mm[i] + TOF_HALT_CLEAR_EXTRA_MM || s_unknown_close[i]) {
            all_clear = false;
        }
    }
    if (close) {
        if (s_tof_streak < 255U) {
            s_tof_streak++;
        }
        if (s_tof_streak >= TOF_HALT_SAMPLES) {
            s_tof_blocked = true;
        }
    } else {
        s_tof_streak = 0;
        if (all_clear) {
            s_tof_blocked = false;
        }
    }
}

bool safety_guard_active(void) { return s_state != SG_CLEAR; }
uint16_t safety_guard_line_events(void) { return s_line_events; }
uint16_t safety_guard_tof_events(void) { return s_tof_events; }
bool safety_guard_tof_gave_up(void) { return s_state == SG_TOF_GAVE_UP; }
bool safety_guard_line_gave_up(void) { return s_state == SG_LINE_GAVE_UP; }
uint8_t safety_guard_state(void) { return (uint8_t)s_state; }

``

## FILE: firmware/control\safety_guard.h
``c
/* Hard safety reflexes that override the trajectory tracker.
 *
 *  - Tape: the ADC watchdog interrupt brakes the motors the moment a line
 *    sensor crosses the tape threshold. The 1 kHz tick confirms it, then backs
 *    off and pivots the nose inward, away from the tape.
 *  - Cube: a ToF reading that is too close - or close and not on the map -
 *    halts the robot; if the way stays blocked it backs off and retries a
 *    limited number of times.
 */
#ifndef SAFETY_GUARD_H
#define SAFETY_GUARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GUARD_CMD_NONE = 0,     /* tracker is in control */
    GUARD_CMD_BRAKE,
    GUARD_CMD_VELOCITY,     /* drive the wheels at the returned speeds */
} guard_cmd_t;

void safety_guard_init(void);
void safety_guard_arm(bool line, bool tof);
void safety_guard_reset(void);                 /* clear state and counters */

void safety_guard_line_irq(void);              /* ADC watchdog ISR */
void safety_guard_tick_1khz(bool left_on_tape, bool right_on_tape);
bool safety_guard_brake_pending(void);         /* an unconfirmed tape hit is being held */
guard_cmd_t safety_guard_command(float *v_left, float *v_right);

/* Latest ranges from the main loop (0xFFFF = no target / sensor absent). */
void safety_guard_tof_update(const uint16_t range_mm[], uint8_t count);
/* The caller knows the map: mark a sensor whose return is close and not
 * explained by a static cube. Call it before safety_guard_tof_update(). */
void safety_guard_tof_unknown(uint8_t sensor, bool close);

bool     safety_guard_active(void);
uint16_t safety_guard_line_events(void);
uint16_t safety_guard_tof_events(void);
bool     safety_guard_tof_gave_up(void);       /* blocked after all retries */
bool     safety_guard_line_gave_up(void);      /* tape retries exceeded */
uint8_t  safety_guard_state(void);             /* internal state, for telemetry only */

#endif

``

## FILE: firmware/control\vel_profile.c
``c
#include "vel_profile.h"

#include <math.h>

#include "robot_config.h"

#define HORIZON_CM 45.0f

float vel_profile_limit(const path_t *path, float s_cm, float v_cruise, float decel,
                        float a_lat_cms2)
{
    if (path == NULL || path->step_mm == 0U) {
        return v_cruise;
    }
    if (!(a_lat_cms2 > 0.0f)) {
        a_lat_cms2 = 0.0f;                   /* NaN in, term off */
    }
    float step = (float)path->step_mm * 0.1f;
    if (step < 0.1f) {
        step = 0.1f;
    }
    float length = path_length_cm(path);
    float v = v_cruise;

    for (float d = 0.0f; d <= HORIZON_CM && s_cm + d <= length; d += step) {
        float v_pt = path_vmax_at(path, s_cm + d, a_lat_cms2);
        float reach = sqrtf(v_pt * v_pt + 2.0f * decel * d);
        if (reach < v) {
            v = reach;
        }
    }
    /* Arrive at the end of the path at crawl speed, never stall short of it. */
    float remaining = length - s_cm;
    if (remaining < 0.0f) {
        remaining = 0.0f;
    }
    float stop = sqrtf(MIN_SPEED_CMS * MIN_SPEED_CMS + 2.0f * decel * remaining);
    if (stop < v) {
        v = stop;
    }
    return v;
}

float vel_profile_ramp(float v_now, float v_target, float accel, float decel, float dt)
{
    if (v_target > v_now) {
        v_now += accel * dt;
        return v_now > v_target ? v_target : v_now;
    }
    v_now -= decel * dt;
    return v_now < v_target ? v_target : v_now;
}

``

## FILE: firmware/control\vel_profile.h
``c
/* Trapezoidal speed profile along a stored path. */
#ifndef VEL_PROFILE_H
#define VEL_PROFILE_H

#include "golden_path.h"

/* Highest speed allowed at arc length s such that every curvature limit
 * ahead (table vmax and the lateral limit a_lat_cms2), and the stop at the
 * end of the path, can still be met at `decel`. a_lat_cms2 <= 0 disables the
 * lateral term. */
float vel_profile_limit(const path_t *path, float s_cm, float v_cruise, float decel,
                        float a_lat_cms2);

/* Move v_now toward v_target without exceeding accel/decel. */
float vel_profile_ramp(float v_now, float v_target, float accel, float decel, float dt);

#endif

``

## FILE: firmware/drivers\drv8833.c
``c
#include "drv8833.h"

#include "bsp.h"
#include "robot_config.h"

void drv8833_init(void)
{
    drv8833_coast();
    drv8833_enable(false);
}

void drv8833_enable(bool on) { bsp_motor_sleep(on); }

/* Slow decay (drive/brake) keeps speed close to linear in duty: one input is
 * held high and the other carries the inverted PWM. */
static void channel(float duty, uint16_t *in_a, uint16_t *in_b)
{
    if (duty > 1.0f) {
        duty = 1.0f;
    } else if (duty < -1.0f) {
        duty = -1.0f;
    }
    uint16_t off = (uint16_t)((1.0f - (duty < 0.0f ? -duty : duty)) * (float)BSP_PWM_MAX);
    if (duty >= 0.0f) {
        *in_a = BSP_PWM_MAX;
        *in_b = off;
    } else {
        *in_a = off;
        *in_b = BSP_PWM_MAX;
    }
}

void drv8833_set(float left, float right)
{
    uint16_t in1, in2, in3, in4;
    channel(left * (float)MOTOR_LEFT_SIGN, &in1, &in2);
    channel(right * (float)MOTOR_RIGHT_SIGN, &in3, &in4);
    bsp_pwm_set(in1, in2, in3, in4);
}

void drv8833_brake(void) { bsp_pwm_set(BSP_PWM_MAX, BSP_PWM_MAX, BSP_PWM_MAX, BSP_PWM_MAX); }
void drv8833_coast(void) { bsp_pwm_set(0, 0, 0, 0); }

``

## FILE: firmware/drivers\drv8833.h
``c
/* DRV8833 dual H-bridge on TIM2 CH1..4 (IN1..IN4) with nSLEEP on PA5. */
#ifndef DRV8833_H
#define DRV8833_H

#include <stdbool.h>

void drv8833_init(void);              /* asleep, outputs coasting */
void drv8833_enable(bool on);         /* nSLEEP */
void drv8833_set(float left, float right);   /* duty -1..+1, slow-decay drive */
void drv8833_brake(void);             /* both windings shorted; ISR safe */
void drv8833_coast(void);

#endif

``

## FILE: firmware/drivers\hc05.c
``c
#include "hc05.h"

#include <stdarg.h>

#include "bsp.h"
#include "fmt.h"

void hc05_init(void)
{
    /* USART1 is brought up by bsp_init(); the module itself needs no setup
     * in data mode (its baud rate is stored with AT+UART). */
}

int hc05_read(void) { return bsp_uart_getc(); }

void hc05_write(const char *data, size_t len) { (void)bsp_uart_write(data, len); }

void hc05_printf(const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) {
        hc05_write(buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1U);
    }
}

``

## FILE: firmware/drivers\hc05.h
``c
/* HC-05 Bluetooth SPP bridge on USART1 (transparent UART, 115200 8N1). */
#ifndef HC05_H
#define HC05_H

#include <stddef.h>

void hc05_init(void);
int  hc05_read(void);                                   /* next byte or -1 */
void hc05_write(const char *data, size_t len);          /* non-blocking, drops on overflow */
void hc05_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif

``

## FILE: firmware/drivers\itr1502.c
``c
#include "itr1502.h"

#include "bsp.h"
#include "robot_config.h"

static volatile uint16_t s_threshold = LINE_DEFAULT_THRESHOLD;
static uint32_t s_sum[2], s_count;

static void apply_window(void)
{
#if LINE_TAPE_IS_LOW
    bsp_adc_watchdog_window(s_threshold, 0x0FFFU);   /* trips below the threshold */
#else
    bsp_adc_watchdog_window(0U, s_threshold);        /* trips above the threshold */
#endif
}

void itr1502_init(void)
{
    bsp_line_led_enable(true);
    s_threshold = LINE_DEFAULT_THRESHOLD;
    apply_window();
    itr1502_calibration_reset();
}

uint16_t itr1502_raw(line_side_t side)
{
    return side == LINE_LEFT ? bsp_adc_line_left() : bsp_adc_line_right();
}

bool itr1502_on_tape(line_side_t side)
{
#if LINE_TAPE_IS_LOW
    return itr1502_raw(side) < s_threshold;
#else
    return itr1502_raw(side) > s_threshold;
#endif
}

uint16_t itr1502_threshold(void) { return s_threshold; }

void itr1502_calibration_reset(void)
{
    s_sum[0] = s_sum[1] = 0;
    s_count = 0;
}

void itr1502_calibration_feed(void)
{
    if (s_count < 60000U) {
        s_sum[0] += bsp_adc_line_left();
        s_sum[1] += bsp_adc_line_right();
        s_count++;
    }
}

bool itr1502_calibration_commit(void)
{
    if (s_count < 50U) {
        return false;
    }
    uint32_t l = s_sum[0] / s_count, r = s_sum[1] / s_count;
#if LINE_TAPE_IS_LOW
    uint32_t floor = l < r ? l : r;              /* the darker of the two */
    if (floor < 1500U) {
        return false;                            /* not a bright floor: wrong polarity or on tape */
    }
    /* Argon: 40% of bright floor prevents false trips on tile grout lines (2mm)
     * while decisively catching 19mm black tape (which drops below 20%). */
    s_threshold = (uint16_t)(floor * 4U / 10U);
#else
    uint32_t floor = l > r ? l : r;
    if (floor > 2500U) {
        return false;
    }
    s_threshold = (uint16_t)(floor + (4095U - floor) / 2U);
#endif
    apply_window();
    return true;
}

void itr1502_irq_arm(bool on) { bsp_adc_watchdog_irq(on); }

/* ---- contrast capture (on-site calibration) ------------------------------ */
#define CAP_MIN_SAMPLES   50U
#define CAP_MIN_CONTRAST  300U   /* ADC counts a single sensor must span */
#define CAP_MIN_WINDOW    100U   /* usable room between tape and floor */

static uint16_t s_cap_min[2], s_cap_max[2];
static uint32_t s_cap_count;

void itr1502_capture_reset(void)
{
    s_cap_min[0] = s_cap_min[1] = 0xFFFFU;
    s_cap_max[0] = s_cap_max[1] = 0U;
    s_cap_count = 0;
}

void itr1502_capture_feed(void)
{
    uint16_t l = bsp_adc_line_left();
    uint16_t r = bsp_adc_line_right();

    if (l < s_cap_min[0]) {
        s_cap_min[0] = l;
    }
    if (l > s_cap_max[0]) {
        s_cap_max[0] = l;
    }
    if (r < s_cap_min[1]) {
        s_cap_min[1] = r;
    }
    if (r > s_cap_max[1]) {
        s_cap_max[1] = r;
    }
    s_cap_count++;
}

bool itr1502_capture_commit(void)
{
    uint32_t span_l, span_r;

    if (s_cap_count < CAP_MIN_SAMPLES) {
        return false;
    }
    /* Both sensors have to have seen the tape and the floor. */
    span_l = (uint32_t)s_cap_max[0] - (uint32_t)s_cap_min[0];
    span_r = (uint32_t)s_cap_max[1] - (uint32_t)s_cap_min[1];
    if (span_l < CAP_MIN_CONTRAST || span_r < CAP_MIN_CONTRAST) {
        return false;
    }
#if LINE_TAPE_IS_LOW
    /* White floor reads high, black tape reads low. The threshold has to sit
     * above the highest tape reading (so the tape always reads "tape") and
     * below the lowest floor reading (so the floor never does). Take the
     * conservative end of both spans and put the threshold 40% up the gap,
     * the same margin the floor calibration uses against tile grout. */
    uint32_t tape = s_cap_min[0] > s_cap_min[1] ? s_cap_min[0] : s_cap_min[1];
    uint32_t floor = s_cap_max[0] < s_cap_max[1] ? s_cap_max[0] : s_cap_max[1];

    if (floor <= tape + CAP_MIN_WINDOW) {
        return false;
    }
    s_threshold = (uint16_t)(tape + (floor - tape) * 2U / 5U);
#else
    /* Mirrored polarity: black tape reads high, the floor reads low. */
    uint32_t tape = s_cap_max[0] < s_cap_max[1] ? s_cap_max[0] : s_cap_max[1];
    uint32_t floor = s_cap_min[0] > s_cap_min[1] ? s_cap_min[0] : s_cap_min[1];

    if (tape <= floor + CAP_MIN_WINDOW) {
        return false;
    }
    s_threshold = (uint16_t)(floor + (tape - floor) * 3U / 5U);
#endif
    apply_window();
    return true;
}

``

## FILE: firmware/drivers\itr1502.h
``c
/* Two downward ITR1502SR40A SMD reflective optical sensors (ADC1 IN8 left, IN9 right).
 * Optimal ground clearance: 4.0 mm (range: 1.0 .. 6.0 mm).
 * Emitter IR LEDs powered via PA8 (LINE_LED_EN -> Q2 N-MOSFET).
 */
#ifndef ITR1502_H
#define ITR1502_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LINE_LEFT = 0, LINE_RIGHT = 1 } line_side_t;

void     itr1502_init(void);
uint16_t itr1502_raw(line_side_t side);
bool     itr1502_on_tape(line_side_t side);   /* one sample against the threshold */
uint16_t itr1502_threshold(void);

/* Moving-average floor calibration during the pre-start phase. Call
 * feed() regularly over the white floor; commit() locks the threshold.
 * Returns false when the spread between left and right is suspiciously
 * wide (check the sensor polarity). */
void itr1502_calibration_reset(void);
void itr1502_calibration_feed(void);
bool itr1502_calibration_commit(void);

/* Contrast capture for the on-site calibration: while the car is slid over
 * the white floor and over the black tape, the darkest and the brightest
 * reading of each sensor are recorded. commit() turns that span into the
 * threshold and applies it to the ADC watchdog.
 * Returns false when the capture saw too little contrast - the sensor is
 * too high, too low or the car never crossed the tape. */
void itr1502_capture_reset(void);
void itr1502_capture_feed(void);
bool itr1502_capture_commit(void);

/* Arm/disarm the ADC watchdog interrupt on the tape threshold. */
void itr1502_irq_arm(bool on);

/* Backward compatibility aliases for TCRT5000 naming */
#define tcrt5000_init                itr1502_init
#define tcrt5000_raw                 itr1502_raw
#define tcrt5000_on_tape             itr1502_on_tape
#define tcrt5000_threshold           itr1502_threshold
#define tcrt5000_calibration_reset   itr1502_calibration_reset
#define tcrt5000_calibration_feed    itr1502_calibration_feed
#define tcrt5000_calibration_commit  itr1502_calibration_commit
#define tcrt5000_irq_arm             itr1502_irq_arm

#endif /* ITR1502_H */

``

## FILE: firmware/drivers\mpu6050.c
``c
#include "mpu6050.h"

#include "bsp.h"
#include "robot_config.h"

#define MPU_ADDR          0x68U
#define REG_SMPLRT_DIV    0x19U
#define REG_CONFIG        0x1AU
#define REG_GYRO_CONFIG   0x1BU
#define REG_ACCEL_CONFIG  0x1CU
#define REG_INT_PIN_CFG   0x37U
#define REG_INT_ENABLE    0x38U
#define REG_ACCEL_XOUT_H  0x3BU
#define REG_PWR_MGMT_1    0x6BU
#define REG_WHO_AM_I      0x75U

#define GYRO_LSB_PER_DPS  65.5f      /* +-500 dps */
#define ACCEL_LSB_PER_G   8192.0f    /* +-4 g */
#define DEG_TO_RAD        0.0174532925f

#define BIAS_WINDOW       250        /* samples: 0.5 s at 500 Hz */
#define BIAS_MAX_SPREAD   131        /* raw LSB: 2 dps peak-to-peak inside a window */
#define BIAS_READY_WINDOWS 4

static volatile int16_t s_last_raw_z;
static volatile float s_bias_raw;             /* running mean of accepted windows */
static uint16_t s_windows;
static uint32_t s_bias_samples;               /* samples fed to the estimator */
static int32_t s_win_sum;
static int16_t s_win_min, s_win_max;
static uint16_t s_win_n;

static bool wr(uint8_t reg, uint8_t val) { return bsp_i2c_write(MPU_ADDR, reg, &val, 1); }

bool mpu6050_init(void)
{
    uint8_t id = 0;

    if (!bsp_i2c_read(MPU_ADDR, REG_WHO_AM_I, &id, 1)) {
        return false;
    }
    /* 0x68 is the genuine part; clones answer with other IDs but behave the same. */
    (void)id;
    if (!wr(REG_PWR_MGMT_1, 0x80U)) {       /* device reset */
        return false;
    }
    bsp_delay_ms(100);
    bool ok = wr(REG_PWR_MGMT_1, 0x01U);    /* wake, clock from gyro X PLL */
    bsp_delay_ms(10);
    ok = ok && wr(REG_CONFIG, 0x03U);       /* DLPF 42 Hz, 1 kHz internal rate */
    ok = ok && wr(REG_SMPLRT_DIV, 0x01U);   /* 500 Hz */
    ok = ok && wr(REG_GYRO_CONFIG, 0x08U);  /* +-500 dps */
    ok = ok && wr(REG_ACCEL_CONFIG, 0x08U); /* +-4 g */
    ok = ok && wr(REG_INT_PIN_CFG, 0x10U);  /* active-high pulse, cleared by any read */
    ok = ok && wr(REG_INT_ENABLE, 0x01U);   /* data ready */
    mpu6050_bias_restart();
    return ok;
}

bool mpu6050_read(mpu6050_sample_t *out)
{
    uint8_t b[14];

    if (!bsp_i2c_read(MPU_ADDR, REG_ACCEL_XOUT_H, b, sizeof b)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        out->accel_g[i] = (float)(int16_t)((b[2 * i] << 8) | b[2 * i + 1]) / ACCEL_LSB_PER_G;
    }
    s_last_raw_z = (int16_t)((b[12] << 8) | b[13]);
    out->gyro_z_rads = (float)IMU_GYRO_Z_SIGN * ((float)s_last_raw_z - s_bias_raw) / GYRO_LSB_PER_DPS * DEG_TO_RAD;
    return true;
}

static void window_restart(void)
{
    s_win_sum = 0;
    s_win_n = 0;
    s_win_min = INT16_MAX;
    s_win_max = INT16_MIN;
}

void mpu6050_bias_restart(void)
{
    s_windows = 0;
    s_bias_samples = 0;
    window_restart();
}

void mpu6050_bias_feed(void)
{
    s_bias_samples++;
    s_win_sum += s_last_raw_z;
    if (s_last_raw_z < s_win_min) {
        s_win_min = s_last_raw_z;
    }
    if (s_last_raw_z > s_win_max) {
        s_win_max = s_last_raw_z;
    }
    if (++s_win_n < BIAS_WINDOW) {
        return;
    }
    if ((int32_t)s_win_max - (int32_t)s_win_min <= BIAS_MAX_SPREAD) {
        float mean = (float)s_win_sum / (float)BIAS_WINDOW;
        /* Plain average at first, then a slow tracker (window = 16). */
        uint16_t n = s_windows < 16U ? s_windows : 15U;
        s_bias_raw = (s_bias_raw * (float)n + mean) / (float)(n + 1U);
        if (s_windows < UINT16_MAX) {
            s_windows++;
        }
    }
    window_restart();
}

bool mpu6050_bias_ready(void) { return s_windows >= BIAS_READY_WINDOWS; }
float mpu6050_bias_dps(void) { return s_bias_raw / GYRO_LSB_PER_DPS; }
uint16_t mpu6050_bias_samples(void) { return (uint16_t)(s_bias_samples > 0xFFFFU ? 0xFFFFU : s_bias_samples); }

``

## FILE: firmware/drivers\mpu6050.h
``c
/* MPU-6050 at 0x68: yaw rate for heading, accelerometer for pickup detection. */
#ifndef MPU6050_H
#define MPU6050_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float gyro_z_rads;      /* bias-corrected, sign per IMU_GYRO_Z_SIGN */
    float accel_g[3];
} mpu6050_sample_t;

bool mpu6050_init(void);                    /* 500 Hz output, +-500 dps, +-4 g */
bool mpu6050_read(mpu6050_sample_t *out);

/* Gyro bias: feed every sample while the robot is at rest. Samples are
 * grouped into half-second windows; a window is kept only if the robot was
 * still. The estimate only ever uses completed windows, so the jolt of a
 * finger on the start button cannot corrupt it. */
void  mpu6050_bias_restart(void);
void  mpu6050_bias_feed(void);              /* uses the last sample read */
bool  mpu6050_bias_ready(void);             /* at least 2 s of quiet data */
float mpu6050_bias_dps(void);
uint16_t mpu6050_bias_samples(void);        /* samples fed since the last restart */

#endif

``

## FILE: firmware/drivers\tcrt5000.h
``c
/* Deprecated: line sensor updated from TCRT5000 to ITR1502SR40A */
#ifndef TCRT5000_H
#define TCRT5000_H

#include "itr1502.h"

#endif /* TCRT5000_H */

``

## FILE: firmware/drivers\vl53l0x.c
``c
/* Initialisation sequence follows ST's VL53L0X API (as distilled in the
 * widely used Pololu Arduino library): data init, static init with the
 * reference SPAD map and default tuning block, then reference calibration.
 */
#include "vl53l0x.h"

#include "bsp.h"
#include "robot_config.h"

#define SYSRANGE_START                              0x00U
#define SYSTEM_SEQUENCE_CONFIG                      0x01U
#define SYSTEM_INTERRUPT_CONFIG_GPIO                0x0AU
#define SYSTEM_INTERRUPT_CLEAR                      0x0BU
#define RESULT_INTERRUPT_STATUS                     0x13U
#define RESULT_RANGE_STATUS                         0x14U
#define FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT 0x44U
#define MSRC_CONFIG_TIMEOUT_MACROP                  0x46U
#define DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD         0x4EU
#define DYNAMIC_SPAD_REF_EN_START_OFFSET            0x4FU
#define PRE_RANGE_CONFIG_VCSEL_PERIOD               0x50U
#define PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI          0x51U
#define MSRC_CONFIG_CONTROL                         0x60U
#define FINAL_RANGE_CONFIG_VCSEL_PERIOD             0x70U
#define FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI        0x71U
#define GPIO_HV_MUX_ACTIVE_HIGH                     0x84U
#define VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV            0x89U
#define I2C_SLAVE_DEVICE_ADDRESS                    0x8AU
#define GLOBAL_CONFIG_SPAD_ENABLES_REF_0            0xB0U
#define GLOBAL_CONFIG_REF_EN_START_SELECT           0xB6U
#define IDENTIFICATION_MODEL_ID                     0xC0U

#define IO_TIMEOUT_MS 200U

static bool s_ok;   /* sticky I2C status for the current init sequence */

static void wr8(const vl53l0x_t *d, uint8_t reg, uint8_t v) { s_ok = bsp_i2c_write(d->addr, reg, &v, 1) && s_ok; }

static void wr16(const vl53l0x_t *d, uint8_t reg, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
    s_ok = bsp_i2c_write(d->addr, reg, b, 2) && s_ok;
}

static uint8_t rd8(const vl53l0x_t *d, uint8_t reg)
{
    uint8_t v = 0;
    s_ok = bsp_i2c_read(d->addr, reg, &v, 1) && s_ok;
    return v;
}

static uint16_t rd16(const vl53l0x_t *d, uint8_t reg)
{
    uint8_t b[2] = { 0, 0 };
    s_ok = bsp_i2c_read(d->addr, reg, b, 2) && s_ok;
    return (uint16_t)((b[0] << 8) | b[1]);
}

/* ---- timing helpers ------------------------------------------------------ */
static uint32_t macro_period_ns(uint8_t vcsel_pclks)
{
    if (vcsel_pclks == 0U) {
        return 1U;
    }
    /* 2304 * pclks * 1655 can exceed 32 bits for a corrupted register value. */
    uint64_t ns = (uint64_t)2304U * (uint64_t)vcsel_pclks * 1655U;
    ns = (ns + 500U) / 1000U;
    return (ns > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)ns;
}

static uint32_t mclks_to_us(uint16_t mclks, uint8_t vcsel_pclks)
{
    uint32_t mp = macro_period_ns(vcsel_pclks);
    if (mp == 0U) {
        return 0U;
    }
    uint64_t us = ((uint64_t)mclks * (uint64_t)mp + mp / 2U) / 1000U;
    return (us > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)us;
}

static uint32_t us_to_mclks(uint32_t us, uint8_t vcsel_pclks)
{
    uint32_t mp = macro_period_ns(vcsel_pclks);
    return (us * 1000U + mp / 2U) / mp;
}

static uint16_t decode_timeout(uint16_t reg) { return (uint16_t)(((reg & 0x00FFU) << ((reg & 0xFF00U) >> 8)) + 1U); }

static uint16_t encode_timeout(uint32_t mclks)
{
    uint32_t ls;
    uint16_t ms = 0;

    if (mclks == 0U) {
        return 0;
    }
    ls = mclks - 1U;
    while ((ls & 0xFFFFFF00U) > 0U) {
        ls >>= 1;
        ms++;
    }
    return (uint16_t)((ms << 8) | (ls & 0xFFU));
}

typedef struct {
    bool tcc, msrc, dss, pre_range, final_range;
    uint8_t pre_pclks, final_pclks;
    uint16_t pre_mclks;
    uint32_t msrc_us, pre_us, final_us;
} seq_t;

static void read_sequence(const vl53l0x_t *d, seq_t *s)
{
    uint8_t cfg = rd8(d, SYSTEM_SEQUENCE_CONFIG);

    s->tcc = (cfg >> 4) & 1U;
    s->dss = (cfg >> 3) & 1U;
    s->msrc = (cfg >> 2) & 1U;
    s->pre_range = (cfg >> 6) & 1U;
    s->final_range = (cfg >> 7) & 1U;

    s->pre_pclks = (uint8_t)((rd8(d, PRE_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    s->msrc_us = mclks_to_us((uint16_t)(rd8(d, MSRC_CONFIG_TIMEOUT_MACROP) + 1U), s->pre_pclks);
    s->pre_mclks = decode_timeout(rd16(d, PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    s->pre_us = mclks_to_us(s->pre_mclks, s->pre_pclks);

    s->final_pclks = (uint8_t)((rd8(d, FINAL_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    uint16_t final_mclks = decode_timeout(rd16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    if (s->pre_range) {
        final_mclks = (uint16_t)(final_mclks - s->pre_mclks);
    }
    s->final_us = mclks_to_us(final_mclks, s->final_pclks);
}

/* Time spent in every enabled step except the final range itself. */
static uint32_t sequence_overhead_us(const seq_t *s, uint32_t start_overhead)
{
    uint32_t us = start_overhead + 960U;

    if (s->tcc) {
        us += s->msrc_us + 590U;
    }
    if (s->dss) {
        us += 2U * (s->msrc_us + 690U);
    } else if (s->msrc) {
        us += s->msrc_us + 660U;
    }
    if (s->pre_range) {
        us += s->pre_us + 660U;
    }
    if (s->final_range) {
        us += 550U;
    }
    return us;
}

static uint32_t get_timing_budget(const vl53l0x_t *d)
{
    seq_t s;
    read_sequence(d, &s);
    return sequence_overhead_us(&s, 1910U) + (s.final_range ? s.final_us : 0U);
}

static bool set_timing_budget(const vl53l0x_t *d, uint32_t budget_us)
{
    seq_t s;

    if (budget_us < 20000U) {
        return false;
    }
    read_sequence(d, &s);
    uint32_t used = sequence_overhead_us(&s, 1320U);
    if (!s.final_range || used > budget_us) {
        return false;
    }
    uint32_t final_mclks = us_to_mclks(budget_us - used, s.final_pclks);
    if (s.pre_range) {
        final_mclks += s.pre_mclks;
    }
    wr16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, encode_timeout(final_mclks));
    return true;
}

/* ---- init steps ---------------------------------------------------------- */
static bool get_spad_info(const vl53l0x_t *d, uint8_t *count, bool *is_aperture)
{
    wr8(d, 0x80, 0x01);
    wr8(d, 0xFF, 0x01);
    wr8(d, 0x00, 0x00);
    wr8(d, 0xFF, 0x06);
    wr8(d, 0x83, rd8(d, 0x83) | 0x04U);
    wr8(d, 0xFF, 0x07);
    wr8(d, 0x81, 0x01);
    wr8(d, 0x80, 0x01);
    wr8(d, 0x94, 0x6B);
    wr8(d, 0x83, 0x00);

    uint32_t t0 = bsp_millis();
    while (rd8(d, 0x83) == 0x00U) {
        if (!s_ok || bsp_millis() - t0 > IO_TIMEOUT_MS) {
            return false;
        }
    }
    wr8(d, 0x83, 0x01);
    uint8_t tmp = rd8(d, 0x92);
    *count = tmp & 0x7FU;
    *is_aperture = (tmp >> 7) & 1U;

    wr8(d, 0x81, 0x00);
    wr8(d, 0xFF, 0x06);
    wr8(d, 0x83, rd8(d, 0x83) & (uint8_t)~0x04U);
    wr8(d, 0xFF, 0x01);
    wr8(d, 0x00, 0x01);
    wr8(d, 0xFF, 0x00);
    wr8(d, 0x80, 0x00);
    return s_ok;
}

static bool ref_calibration(const vl53l0x_t *d, uint8_t vhv_init_byte)
{
    wr8(d, SYSRANGE_START, 0x01U | vhv_init_byte);
    uint32_t t0 = bsp_millis();
    while ((rd8(d, RESULT_INTERRUPT_STATUS) & 0x07U) == 0U) {
        if (!s_ok || bsp_millis() - t0 > IO_TIMEOUT_MS) {
            return false;
        }
    }
    wr8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);
    wr8(d, SYSRANGE_START, 0x00);
    return s_ok;
}

/* ST default tuning settings (register, value). */
static const uint8_t k_tuning[][2] = {
    {0xFF, 0x01}, {0x00, 0x00}, {0xFF, 0x00}, {0x09, 0x00}, {0x10, 0x00}, {0x11, 0x00}, {0x24, 0x01}, {0x25, 0xFF},
    {0x75, 0x00}, {0xFF, 0x01}, {0x4E, 0x2C}, {0x48, 0x00}, {0x30, 0x20}, {0xFF, 0x00}, {0x30, 0x09}, {0x54, 0x00},
    {0x31, 0x04}, {0x32, 0x03}, {0x40, 0x83}, {0x46, 0x25}, {0x60, 0x00}, {0x27, 0x00}, {0x50, 0x06}, {0x51, 0x00},
    {0x52, 0x96}, {0x56, 0x08}, {0x57, 0x30}, {0x61, 0x00}, {0x62, 0x00}, {0x64, 0x00}, {0x65, 0x00}, {0x66, 0xA0},
    {0xFF, 0x01}, {0x22, 0x32}, {0x47, 0x14}, {0x49, 0xFF}, {0x4A, 0x00}, {0xFF, 0x00}, {0x7A, 0x0A}, {0x7B, 0x00},
    {0x78, 0x21}, {0xFF, 0x01}, {0x23, 0x34}, {0x42, 0x00}, {0x44, 0xFF}, {0x45, 0x26}, {0x46, 0x05}, {0x40, 0x40},
    {0x0E, 0x06}, {0x20, 0x1A}, {0x43, 0x40}, {0xFF, 0x00}, {0x34, 0x03}, {0x35, 0x44}, {0xFF, 0x01}, {0x31, 0x04},
    {0x4B, 0x09}, {0x4C, 0x05}, {0x4D, 0x04}, {0xFF, 0x00}, {0x44, 0x00}, {0x45, 0x20}, {0x47, 0x08}, {0x48, 0x28},
    {0x67, 0x00}, {0x70, 0x04}, {0x71, 0x01}, {0x72, 0xFE}, {0x76, 0x00}, {0x77, 0x00}, {0xFF, 0x01}, {0x0D, 0x01},
    {0xFF, 0x00}, {0x80, 0x01}, {0x01, 0xF8}, {0xFF, 0x01}, {0x8E, 0x01}, {0x00, 0x01}, {0xFF, 0x00}, {0x80, 0x00},
};

bool vl53l0x_init(vl53l0x_t *dev, uint8_t new_addr, uint32_t timing_budget_us)
{
    uint8_t id = 0;

    dev->present = false;
    dev->addr = VL53L0X_DEFAULT_ADDR;
    s_ok = true;

    if (!bsp_i2c_read(dev->addr, IDENTIFICATION_MODEL_ID, &id, 1) || id != 0xEEU) {
        return false;
    }
    wr8(dev, I2C_SLAVE_DEVICE_ADDRESS, new_addr & 0x7FU);
    if (!s_ok) {
        return false;
    }
    dev->addr = new_addr & 0x7FU;

    /* Data init: 2V8 I/O, standard I2C mode, capture the stop variable. */
    wr8(dev, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV, rd8(dev, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV) | 0x01U);
    wr8(dev, 0x88, 0x00);
    wr8(dev, 0x80, 0x01);
    wr8(dev, 0xFF, 0x01);
    wr8(dev, 0x00, 0x00);
    dev->stop_variable = rd8(dev, 0x91);
    wr8(dev, 0x00, 0x01);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, 0x80, 0x00);

    /* No signal-rate checks for MSRC / pre-range; return limit 0.25 MCPS. */
    wr8(dev, MSRC_CONFIG_CONTROL, rd8(dev, MSRC_CONFIG_CONTROL) | 0x12U);
    wr16(dev, FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, 32U);
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xFF);

    /* Static init: reference SPADs. */
    uint8_t spad_count = 0, map[6];
    bool aperture = false;
    if (!get_spad_info(dev, &spad_count, &aperture)) {
        return false;
    }
    s_ok = bsp_i2c_read(dev->addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6) && s_ok;
    wr8(dev, 0xFF, 0x01);
    wr8(dev, DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    wr8(dev, DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);

    uint8_t first = aperture ? 12U : 0U, enabled = 0;
    for (uint8_t i = 0; i < 48U; i++) {
        if (i < first || enabled == spad_count) {
            map[i / 8U] &= (uint8_t)~(1U << (i % 8U));
        } else if ((map[i / 8U] >> (i % 8U)) & 1U) {
            enabled++;
        }
    }
    s_ok = bsp_i2c_write(dev->addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6) && s_ok;

    for (unsigned i = 0; i < sizeof k_tuning / sizeof k_tuning[0]; i++) {
        wr8(dev, k_tuning[i][0], k_tuning[i][1]);
    }

    /* Interrupt on new sample ready, active low (GPIO1 is not wired; the
     * status register is polled instead). */
    wr8(dev, SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    wr8(dev, GPIO_HV_MUX_ACTIVE_HIGH, rd8(dev, GPIO_HV_MUX_ACTIVE_HIGH) & (uint8_t)~0x10U);
    wr8(dev, SYSTEM_INTERRUPT_CLEAR, 0x01);

    uint32_t budget = get_timing_budget(dev);
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xE8);          /* disable MSRC and TCC */
    (void)set_timing_budget(dev, budget);

    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0x01);          /* VHV calibration */
    if (!ref_calibration(dev, 0x40)) {
        return false;
    }
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0x02);          /* phase calibration */
    if (!ref_calibration(dev, 0x00)) {
        return false;
    }
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xE8);

    if (timing_budget_us != 0U) {
        (void)set_timing_budget(dev, timing_budget_us);
    }

    /* Back-to-back continuous ranging. */
    wr8(dev, 0x80, 0x01);
    wr8(dev, 0xFF, 0x01);
    wr8(dev, 0x00, 0x00);
    wr8(dev, 0x91, dev->stop_variable);
    wr8(dev, 0x00, 0x01);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, 0x80, 0x00);
    wr8(dev, SYSRANGE_START, 0x02);

    dev->present = s_ok;
    return s_ok;
}

bool vl53l0x_poll(vl53l0x_t *dev, uint16_t *range_mm)
{
    uint8_t status, b[12];

    if (!dev->present) {
        return false;
    }
    /* Most polls find no sample yet: probe the 1-byte status first
     * (~4 bus bytes) and only then burst the result block (~16 bytes). */
    if (!bsp_i2c_read(dev->addr, RESULT_INTERRUPT_STATUS, &status, 1)) {
        return false;
    }
    if ((status & 0x07U) == 0U) {
        return false; /* sample not ready yet */
    }
    /* 12 bytes from RESULT_RANGE_STATUS (0x14):
     * b[0]: range status (bits 6:3 = status code, 11 = STATUS_GOOD)
     * b[6..7]: peak signal rate, 9.7 fixed point (signal >= 13 is ~0.1 Mcps)
     * b[10..11]: range in mm (big endian)
     */
    if (!bsp_i2c_read(dev->addr, RESULT_RANGE_STATUS, b, sizeof b)) {
        return false;
    }

    uint8_t clear = 0x01U;
    (void)bsp_i2c_write(dev->addr, SYSTEM_INTERRUPT_CLEAR, &clear, 1);

    uint8_t range_status = (b[0] & 0x78U) >> 3;
    uint16_t signal = (uint16_t)((b[6] << 8) | b[7]);
    uint16_t mm = (uint16_t)((b[10] << 8) | b[11]);

    /* STATUS_GOOD is 11. Low signal rate (< 0.1 Mcps) indicates weak reflection/noise */
    if (range_status != 11U || signal < 13U || mm == 0U || mm >= TOF_MAX_VALID_MM) {
        *range_mm = VL53L0X_OUT_OF_RANGE;
    } else {
        *range_mm = mm;
    }
    return true;
}

``

## FILE: firmware/drivers\vl53l0x.h
``c
/* VL53L0X time-of-flight ranger (register-level driver, continuous mode). */
#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdbool.h>
#include <stdint.h>

#define VL53L0X_DEFAULT_ADDR 0x29U
#define VL53L0X_OUT_OF_RANGE 0xFFFFU

typedef struct {
    uint8_t addr;            /* 7-bit */
    uint8_t stop_variable;
    bool    present;
} vl53l0x_t;

/* Bring up one sensor that has just been released from XSHUT (so it answers
 * at 0x29), move it to new_addr and start back-to-back ranging. */
bool vl53l0x_init(vl53l0x_t *dev, uint8_t new_addr, uint32_t timing_budget_us);

/* Non-blocking: true when a new measurement was read. *range_mm is
 * VL53L0X_OUT_OF_RANGE when the sensor saw no target. */
bool vl53l0x_poll(vl53l0x_t *dev, uint16_t *range_mm);

#endif

``

## FILE: firmware/navigation\golden_path.c
``c
#include "golden_path.h"

#include <math.h>

float path_length_cm(const path_t *path) { return (float)(path->n - 1U) * (float)path->step_mm * 0.1f; }

/* Segment index and fraction for an arc length, clamped to the path. */
static uint16_t locate(const path_t *path, float s_cm, float *frac)
{
    float f = s_cm * 10.0f / (float)path->step_mm;

    if (f <= 0.0f) {
        *frac = 0.0f;
        return 0;
    }
    if (f >= (float)(path->n - 1U)) {
        *frac = 1.0f;
        return (uint16_t)(path->n - 2U);
    }
    uint16_t i = (uint16_t)f;
    *frac = f - (float)i;
    return i;
}

void path_point_at(const path_t *path, float s_cm, float *x_cm, float *y_cm)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    const path_pt_t *a = &path->pts[i], *b = &path->pts[i + 1U];

    *x_cm = 0.1f * ((float)a->x_mm + t * (float)(b->x_mm - a->x_mm));
    *y_cm = 0.1f * ((float)a->y_mm + t * (float)(b->y_mm - a->y_mm));
}

float path_heading_at(const path_t *path, float s_cm)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    const path_pt_t *a = &path->pts[i], *b = &path->pts[i + 1U];

    return atan2f((float)(b->y_mm - a->y_mm), (float)(b->x_mm - a->x_mm));
}

/* Circumcircle curvature through three consecutive table points, in 1/cm.
 * On a 8.5 cm arc sampled every 2 cm this reads back the true radius to
 * better than 1 %, straight segments give ~0. */
float path_curv_at(const path_t *path, uint16_t i)
{
    float v1x, v1y, v2x, v2y, cross, den;

    if (path == NULL || path->pts == NULL || path->n < 3U) {
        return 0.0f;
    }
    if (i < 1U) {
        i = 1U;
    }
    if (i > path->n - 2U) {
        i = (uint16_t)(path->n - 2U);
    }
    v1x = 0.1f * (float)(path->pts[i].x_mm - path->pts[i - 1U].x_mm);
    v1y = 0.1f * (float)(path->pts[i].y_mm - path->pts[i - 1U].y_mm);
    v2x = 0.1f * (float)(path->pts[i + 1U].x_mm - path->pts[i].x_mm);
    v2y = 0.1f * (float)(path->pts[i + 1U].y_mm - path->pts[i].y_mm);

    cross = v1x * v2y - v1y * v2x;
    den = sqrtf(v1x * v1x + v1y * v1y) * sqrtf(v2x * v2x + v2y * v2y) *
          sqrtf((v1x + v2x) * (v1x + v2x) + (v1y + v2y) * (v1y + v2y));
    if (den < 1e-6f) {
        return 0.0f;
    }
    return 2.0f * cross / den;
}

float path_vmax_at(const path_t *path, float s_cm, float a_lat_cms2)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    uint8_t a = path->vmax_cms[i], b = path->vmax_cms[i + 1U];
    float vmax = (float)(a < b ? a : b);

    if (a_lat_cms2 > 1.0f) {
        /* The table stores integer millimetres, so a single circumcircle
         * reads noisy (radius +/- 20 % at a 2 cm sample step). Take the most
         * conservative of three samples: the cap may sit ~10 % low, never
         * meaningfully above the true lateral limit. */
        float k = fabsf(path_curv_at(path, i));
        float k_prev = fabsf(path_curv_at(path, i - 1U));
        float k_next = fabsf(path_curv_at(path, i + 1U));

        if (k_prev > k) {
            k = k_prev;
        }
        if (k_next > k) {
            k = k_next;
        }
        if (k > 1e-4f) {
            float v_lat = sqrtf(a_lat_cms2 / k);

            if (v_lat < vmax) {
                vmax = v_lat;
            }
        }
    }
    return vmax;
}

float path_project(const path_t *path, float x_cm, float y_cm, float s_from, float s_to, float *dist_cm)
{
    float step = (float)path->step_mm * 0.1f;
    float t;
    uint16_t i0 = locate(path, s_from, &t);
    uint16_t i1 = locate(path, s_to, &t);
    float best_d2 = 1e12f, best_s = (float)i0 * step;

    for (uint16_t i = i0; i <= i1; i++) {
        float ax = 0.1f * (float)path->pts[i].x_mm, ay = 0.1f * (float)path->pts[i].y_mm;
        float ex = 0.1f * (float)path->pts[i + 1U].x_mm - ax, ey = 0.1f * (float)path->pts[i + 1U].y_mm - ay;
        float l2 = ex * ex + ey * ey;
        float u = l2 > 1e-6f ? ((x_cm - ax) * ex + (y_cm - ay) * ey) / l2 : 0.0f;

        if (u < 0.0f) {
            u = 0.0f;
        } else if (u > 1.0f) {
            u = 1.0f;
        }
        float dx = x_cm - (ax + u * ex), dy = y_cm - (ay + u * ey);
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_s = ((float)i + u) * step;
        }
    }
    if (dist_cm) {
        *dist_cm = sqrtf(best_d2);
    }
    return best_s;
}

``

## FILE: firmware/navigation\golden_path.h
``c
/* The Run-2 trajectory through the 17 published static cubes.
 *
 * The table lives in golden_path_data.c, generated offline by
 * firmware/tools/gen_golden_path.py with the simulator's planner. Points are
 * equally spaced, so arc length = index * step.
 *
 * Frame: the START frame. (0, 0) is the axle centre at the moment the run
 * starts, +Y is where the nose points, +X is to the right - the arena axes
 * shifted by g_path_origin_arena, so no rotation is involved.
 */
#ifndef GOLDEN_PATH_H
#define GOLDEN_PATH_H

#include <stdint.h>

typedef struct {
    int16_t x_mm, y_mm;
} path_pt_t;

typedef struct {
    const path_pt_t *pts;
    const uint8_t   *vmax_cms;       /* curvature speed limit per point */
    const uint16_t  *ckpt_s_mm;      /* arc length of each resume checkpoint */
    uint16_t n;
    uint16_t step_mm;
} path_t;

extern const path_t    g_golden_path;
extern const path_pt_t g_path_origin_arena;     /* where (0, 0) sits on the arena: place the car here */
extern const path_pt_t g_static_cubes[];        /* cube centres, start frame */
extern const uint8_t   g_static_cube_count;
/* Checkpoint 0 is the start; checkpoint k is the pose right after the whole
 * car has crossed part line k - where the rules put it back after a "chinh xe". */
extern const uint8_t   g_path_num_checkpoints;

float path_length_cm(const path_t *path);
void  path_point_at(const path_t *path, float s_cm, float *x_cm, float *y_cm);
float path_heading_at(const path_t *path, float s_cm);

/* Signed discrete curvature at sample i (1/cm, + = left): circumcircle of
 * pts[i-1..i+1]. 0 where the table is straight or degenerate. */
float path_curv_at(const path_t *path, uint16_t i);

/* Speed cap at arc length s: the table limit and, when a_lat_cms2 > 0, the
 * lateral limit sqrt(a_lat / |curvature|) from the local geometry. */
float path_vmax_at(const path_t *path, float s_cm, float a_lat_cms2);

/* Arc length of the point on the path closest to (x, y), searched between
 * s_from and s_to. dist_cm (optional) receives the distance to it. */
float path_project(const path_t *path, float x_cm, float y_cm, float s_from, float s_to, float *dist_cm);

#endif

``

## FILE: firmware/navigation\golden_path_data.c
``c
/* GENERATED by firmware/tools/gen_golden_path.py - do not edit by hand.
 * layout: official-2026-10-12, rules 2026-10-12, route radius 8.5 cm
 * start frame: (0, 0) = arena (19.5, -7.0) cm, +Y up the start leg
 */
#include "golden_path.h"

const path_pt_t g_path_origin_arena = { 195, -70 };

const uint8_t g_static_cube_count = 17U;
const path_pt_t g_static_cubes[] = {
    { -145, 220 },
    { 355, 320 },
    { 105, 420 },
    { 355, 520 },
    { -145, 620 },
    { -145, 820 },
    { 155, 970 },
    { 255, 1220 },
    { 455, 820 },
    { 555, 720 },
    { 655, 1070 },
    { 755, 720 },
    { 955, 1220 },
    { 1055, 920 },
    { 1255, 520 },
    { 1555, 320 },
    { 1255, 220 },
};

static const path_pt_t pts[] = {
    {0,0}, {0,20}, {0,40}, {0,60}, {0,80}, {0,100},
    {0,120}, {0,140}, {0,160}, {0,180}, {0,200}, {-1,220},
    {-2,240}, {-4,260}, {-8,279}, {-13,299}, {-19,318}, {-26,337},
    {-31,356}, {-35,376}, {-38,395}, {-39,415}, {-38,435}, {-36,455},
    {-32,475}, {-25,494}, {-17,512}, {-6,528}, {6,544}, {19,560},
    {32,575}, {45,590}, {58,605}, {71,620}, {84,635}, {98,650},
    {111,665}, {124,680}, {137,695}, {150,710}, {164,725}, {177,741},
    {190,756}, {203,771}, {216,786}, {230,801}, {243,816}, {256,831},
    {269,846}, {282,861}, {296,876}, {309,891}, {323,905}, {337,919},
    {352,932}, {368,944}, {386,953}, {405,959}, {425,962}, {445,964},
    {465,964}, {485,962}, {505,959}, {524,954}, {543,948}, {561,940},
    {579,931}, {596,921}, {614,911}, {631,901}, {649,892}, {667,884},
    {686,877}, {706,872}, {725,869}, {745,866}, {765,864}, {785,862},
    {805,859}, {824,855}, {843,849}, {862,841}, {880,833}, {898,824},
    {916,815}, {933,806}, {951,797}, {969,788}, {987,779}, {1006,771},
    {1024,764}, {1043,757}, {1060,747}, {1075,734}, {1084,716}, {1088,696},
    {1089,676}, {1090,656}, {1090,636}, {1090,616}, {1090,596}, {1090,576},
    {1090,556}, {1090,536}, {1090,516}, {1090,496}, {1090,476}, {1090,456},
    {1090,436}, {1090,416}, {1090,396}, {1090,376}, {1090,356}, {1090,336},
    {1090,316}, {1090,296}, {1090,276}, {1090,256}, {1090,236}, {1090,216},
    {1090,196}, {1090,176}, {1090,156}, {1090,136}, {1090,116}, {1090,96},
    {1090,76}, {1090,56}, {1090,36}, {1090,16}, {1090,-4}, {1090,-24},
    {1090,-44}, {1090,-64}, {1090,-84}, {1090,-90},
};
static const uint8_t vmax[] = {
    45,45,45,45,45,45,45,45,45,45,45,45,45,41,41,45,45,45,41,38,
    39,39,37,34,31,31,33,39,45,45,45,45,45,45,45,45,45,45,45,45,
    45,45,45,45,45,45,45,45,45,45,45,45,45,41,33,29,28,30,33,38,
    40,39,37,36,39,45,45,45,45,45,45,41,38,39,45,45,45,45,41,39,
    41,45,45,45,45,45,45,45,45,45,45,30,21,19,22,28,42,45,45,45,
    45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,
    45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,45,
};
const uint8_t g_path_num_checkpoints = 24U;
static const uint16_t ckpt[] = {
    0, 220, 320, 420, 540, 660, 800, 920, 1040, 1180, 1300, 1420,
    1500, 1620, 1720, 1840, 1900, 1940, 1960, 2060, 2160, 2260, 2360, 2460,
};

const path_t g_golden_path = { pts, vmax, ckpt, 136U, 20U };

``

## FILE: firmware/navigation\path_smooth.c
``c
#include "path_smooth.h"

#include <math.h>

#include "robot_config.h"

#define MIN_FILLET_RAD 0.02f   /* below this the joint counts as straight */
#define VMAX_UNLIMITED 255U

/* Emitter: walks the geometry and drops a sample every `step` of arc length,
 * so the spacing is uniform across straight and arc pieces alike. (px, py) is
 * the start of the current piece (end of the previous one) and s is the arc
 * length at that point - both are independent of which samples were emitted. */
typedef struct {
    path_smooth_t *o;
    uint16_t n;        /* samples emitted */
    float s;           /* arc length at the current piece start, cm */
    float next;        /* arc length of the next sample to emit, cm */
    float step;        /* sample spacing, cm */
    float px, py;      /* piece start point, cm */
} emitter_t;

static bool em_put(emitter_t *e, float x_cm, float y_cm, uint8_t vmax)
{
    if (e->n >= PATH_SMOOTH_MAX_PTS) {
        return false;
    }
    e->o->pts[e->n].x_mm = (int16_t)lroundf(x_cm * 10.0f);
    e->o->pts[e->n].y_mm = (int16_t)lroundf(y_cm * 10.0f);
    e->o->vmax_cms[e->n] = vmax;
    e->n++;
    return true;
}

/* Straight piece from the current piece start to (x_cm, y_cm), exclusive. */
static bool em_line(emitter_t *e, float x_cm, float y_cm)
{
    float dx = x_cm - e->px, dy = y_cm - e->py;
    float d = sqrtf(dx * dx + dy * dy);

    if (d > 1e-6f) {
        while (e->next <= e->s + d - 1e-6f) {
            float t = e->next - e->s;

            if (!em_put(e, e->px + t * dx / d, e->py + t * dy / d, VMAX_UNLIMITED)) {
                return false;
            }
            e->next += e->step;
        }
    }
    e->s += d;
    e->px = x_cm;
    e->py = y_cm;
    return true;
}

/* Arc piece of `phi` rad of sweep around (cx, cy) with radius r, turning
 * left when side > 0. th1 is the polar angle of the arc entry point, which
 * must coincide with the current piece start. vmax is baked from the lateral
 * limit at r. */
static bool em_arc(emitter_t *e, float cx, float cy, float r, float th1,
                   float side, float phi, uint8_t vmax)
{
    float arc_len = r * phi;
    float th_end = th1 + side * phi;

    if (arc_len > 1e-6f) {
        while (e->next <= e->s + arc_len - 1e-6f) {
            float th = th1 + side * phi * ((e->next - e->s) / arc_len);

            if (!em_put(e, cx + r * cosf(th), cy + r * sinf(th), vmax)) {
                return false;
            }
            e->next += e->step;
        }
    }
    e->s += arc_len;
    e->px = cx + r * cosf(th_end);       /* the arc ends exactly on T2 */
    e->py = cy + r * sinf(th_end);
    return true;
}

bool path_smooth_build(path_smooth_t *out, const path_pt_t *wp, uint16_t n_wp,
                       uint16_t step_mm, float radius_cm,
                       const uint8_t *ckpt_idx, uint8_t n_ckpt)
{
    emitter_t e;
    float t_prev;
    uint8_t ckpt_k;
    uint16_t j;

    if (out == NULL || wp == NULL || n_wp < 2U || step_mm == 0U ||
        radius_cm < 0.5f || n_ckpt > PATH_SMOOTH_MAX_CKPT ||
        (ckpt_idx == NULL && n_ckpt != 0U)) {
        return false;
    }
    e.o = out;
    e.n = 0U;
    e.s = 0.0f;
    e.step = 0.1f * (float)step_mm;
    if (e.step < 0.1f) {
        e.step = 0.1f;
    }
    e.next = e.step;
    e.px = 0.1f * (float)wp[0].x_mm;
    e.py = 0.1f * (float)wp[0].y_mm;
    out->n_ckpt = 0U;
    ckpt_k = 0U;
    t_prev = 0.0f;

    if (!em_put(&e, e.px, e.py, VMAX_UNLIMITED)) {
        return false;
    }
    while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == 0U) {
        out->ckpt_s_mm[ckpt_k++] = 0U;
    }

    for (j = 1U; j + 1U < n_wp; j++) {
        float in_x = 0.1f * (float)(wp[j].x_mm - wp[j - 1U].x_mm);
        float in_y = 0.1f * (float)(wp[j].y_mm - wp[j - 1U].y_mm);
        float out_x = 0.1f * (float)(wp[j + 1U].x_mm - wp[j].x_mm);
        float out_y = 0.1f * (float)(wp[j + 1U].y_mm - wp[j].y_mm);
        float l_in = sqrtf(in_x * in_x + in_y * in_y);
        float l_out = sqrtf(out_x * out_x + out_y * out_y);
        float cross, dot, phi, tan_half, t, r, side;
        float t1x, t1y, nx, ny, cx, cy, th1;

        if (l_in < 1e-4f || l_out < 1e-4f) {
            return false;                    /* repeated waypoint */
        }
        in_x /= l_in;
        in_y /= l_in;
        out_x /= l_out;
        out_y /= l_out;

        cross = in_x * out_y - in_y * out_x; /* + : turn left */
        dot = in_x * out_x + in_y * out_y;
        phi = atan2f(fabsf(cross), dot);

        if (phi < MIN_FILLET_RAD) {
            if (!em_line(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_prev = 0.0f;
            continue;
        }

        /* Tangent length from the vertex: t = R * tan(phi/2) (right triangle
         * vertex-tangent point-centre). Cap it so the fillets at both ends
         * of one leg can never overlap: corner j-1 already consumed t_prev
         * of this leg's start, so t <= l_in - t_prev (the next corner caps
         * itself against what this one leaves). */
        tan_half = tanf(0.5f * phi);
        t = radius_cm * tan_half;
        if (t > l_in - t_prev) {
            t = l_in - t_prev;
        }
        if (t > l_out) {
            t = l_out;
        }
        if (t < 0.5f * e.step) {             /* no room: pass straight through */
            if (!em_line(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_prev = 0.0f;
            continue;
        }
        r = t / tan_half;                    /* shrunk radius R_eff */
        side = cross > 0.0f ? 1.0f : -1.0f;

        t1x = 0.1f * (float)wp[j].x_mm - in_x * t;
        t1y = 0.1f * (float)wp[j].y_mm - in_y * t;
        nx = -side * in_y;                   /* inward normal of the entry leg */
        ny = side * in_x;
        cx = t1x + r * nx;
        cy = t1y + r * ny;
        th1 = atan2f(t1y - cy, t1x - cx);

        if (!em_line(&e, t1x, t1y)) {
            return false;
        }
        while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == j) {
            /* mid-arc: closest sampled point to the corner itself */
            out->ckpt_s_mm[ckpt_k++] = (uint16_t)lroundf(100.0f * (e.s + 0.5f * r * phi));
        }

        {
            float v_arc = sqrtf(A_LAT_MAX_CMS2 * r);
            uint8_t vmax = v_arc > (float)VMAX_UNLIMITED ? VMAX_UNLIMITED : (uint8_t)(v_arc < 1.0f ? 1.0f : v_arc);

            if (!em_arc(&e, cx, cy, r, th1, side, phi, vmax)) {
                return false;
            }
        }
        t_prev = t;
    }

    if (!em_line(&e, 0.1f * (float)wp[n_wp - 1U].x_mm, 0.1f * (float)wp[n_wp - 1U].y_mm)) {
        return false;
    }
    if (!em_put(&e, 0.1f * (float)wp[n_wp - 1U].x_mm, 0.1f * (float)wp[n_wp - 1U].y_mm,
                VMAX_UNLIMITED)) {
        return false;
    }
    while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == n_wp - 1U) {
        out->ckpt_s_mm[ckpt_k++] = (uint16_t)lroundf(100.0f * e.s);
    }
    out->n_ckpt = ckpt_k;

    out->path.pts = out->pts;
    out->path.vmax_cms = out->vmax_cms;
    out->path.ckpt_s_mm = out->ckpt_s_mm;
    out->path.n = e.n;
    out->path.step_mm = step_mm;
    return e.n >= 2U;
}

``

## FILE: firmware/navigation\path_smooth.h
``c
/* Smooth Transition Arc builder: converts a waypoint polyline into an
 * equally spaced path table whose corners are circular fillet arcs (G1
 * continuous, constant curvature per corner - a constant-curvature arc keeps
 * the lateral acceleration exactly at v^2/R, which a quadratic Bezier does
 * not). Static buffers only, no dynamic allocation.
 *
 * A 90 deg corner with radius R has tangent length t = R; a 45 deg corner
 * t = R * tan(22.5 deg) = 0.41 R. Where the adjacent legs are too short the
 * radius shrinks (t is capped by the free length of each leg) so the arc
 * never crosses a neighbouring corner. R = 8.0 cm needs legs >= 16 cm for a
 * 90 deg corner: the fillet stays inside the 16.8 cm grid cell.
 */
#ifndef PATH_SMOOTH_H
#define PATH_SMOOTH_H

#include <stdbool.h>
#include <stdint.h>

#include "golden_path.h"

#define PATH_SMOOTH_MAX_WP   128U  /* waypoints in */
#define PATH_SMOOTH_MAX_PTS  512U  /* samples out */
#define PATH_SMOOTH_MAX_CKPT 32U

typedef struct {
    path_pt_t pts[PATH_SMOOTH_MAX_PTS];
    uint8_t   vmax_cms[PATH_SMOOTH_MAX_PTS];
    uint16_t  ckpt_s_mm[PATH_SMOOTH_MAX_CKPT];
    path_t    path;              /* view over the buffers above */
    uint8_t   n_ckpt;
} path_smooth_t;

/* Build the sampled path. wp is the polyline in mm (as in golden_path_data.c),
 * ckpt_idx lists waypoint indices (ascending) that become resume checkpoints;
 * a corner checkpoint lands mid-arc. Arc samples get vmax = sqrt(A_LAT_MAX *
 * R_eff) baked in; the live ALAT limit in path_vmax_at() applies on top.
 * false: arguments invalid, polyline degenerate, or the buffers overflow. */
bool path_smooth_build(path_smooth_t *out, const path_pt_t *wp, uint16_t n_wp,
                       uint16_t step_mm, float radius_cm,
                       const uint8_t *ckpt_idx, uint8_t n_ckpt);

#endif /* PATH_SMOOTH_H */

``

## FILE: firmware/navigation\tof_ray.c
``c
#include "tof_ray.h"

#include <math.h>

#include "golden_path.h"
#include "robot_config.h"

#define CUBE_HALF_CM     5.0f
#define CUBE_DIAG_CM     7.1f
#define CONE_SLACK_RAD   0.35f    /* TUNE: heading drift + soft cone edge */

static const float k_mount_x[TOF_COUNT] = TOF_MOUNT_X_CM;
static const float k_mount_y[TOF_COUNT] = TOF_MOUNT_Y_CM;
static const float k_mount_a[TOF_COUNT] = TOF_MOUNT_ANGLE_RAD;

bool tof_ray_hits_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float px = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor];
    float py = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor];
    float a = pose->th + k_mount_a[sensor];
    float dx = cosf(a), dy = sinf(a);
    float r = 0.1f * (float)range_mm;

    for (uint8_t i = 0; i < g_static_cube_count; i++) {
        float vx = 0.1f * (float)g_static_cubes[i].x_mm - px, vy = 0.1f * (float)g_static_cubes[i].y_mm - py;
        float along = vx * dx + vy * dy, lateral = vx * dy - vy * dx;

        if (along <= 0.0f) {
            continue;                        /* behind the sensor */
        }
        /* Closest point of the cube, and how wide it looks from here. */
        float ex = fabsf(vx) - CUBE_HALF_CM, ey = fabsf(vy) - CUBE_HALF_CM;
        float nearest = sqrtf((ex > 0.0f ? ex * ex : 0.0f) + (ey > 0.0f ? ey * ey : 0.0f));
        float half_width = atan2f(CUBE_DIAG_CM, sqrtf(vx * vx + vy * vy));

        if (fabsf(atan2f(lateral, along)) <= TOF_HALF_FOV_RAD + half_width + CONE_SLACK_RAD &&
            r >= nearest - TOF_STATIC_TOL_CM && r <= nearest + CUBE_DIAG_CM + TOF_STATIC_TOL_CM) {
            return true;
        }
    }
    return false;
}

void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float a = pose->th + k_mount_a[sensor];
    float r = 0.1f * (float)range_mm;

    *x_cm = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor] + r * cosf(a);
    *y_cm = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor] + r * sinf(a);
}

``

## FILE: firmware/navigation\tof_ray.h
``c
/* Geometry of one ToF sample: where the beam of a sensor ended. */
#ifndef TOF_RAY_H
#define TOF_RAY_H

#include <stdbool.h>
#include <stdint.h>

#include "odometry.h"

/* True when one of the static cubes of the map accounts for this return. */
bool tof_ray_hits_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm);

/* Position (cm, same frame as the pose) of the surface a ToF sample hit - used for Run-1 mapping. */
void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm);

#endif

``

## FILE: firmware/tools\host_sim.c
``c
/* Host-side check of the Run-2 navigation code (no hardware needed).
 *
 * Drives an ideal differential-drive robot along the golden path using the
 * real firmware modules (path table, pure pursuit, speed profile) and a
 * ray-cast ToF model, starting at pose (0, 0, 90 deg) exactly like the car
 * does when START is pressed. It reports whether the run finishes, how close
 * the centreline gets to a cube, and whether the ToF guard would halt the car:
 * it must not on the static map, and it must in front of a cube that is not
 * on the map.
 *
 *   cd firmware
 *   gcc -O2 -Iapp -Icontrol -Inavigation tools/host_sim.c navigation/golden_path.c
 *       navigation/golden_path_data.c navigation/tof_ray.c control/pure_pursuit.c control/vel_profile.c
 *       -lm -o build/host_sim
 *   build/host_sim                       # static map only
 *   build/host_sim 0 0 135 65            # plus an unannounced cube at arena (135, 65) cm
 *   build/host_sim 0.5 1.5               # car put down 0.5 cm to the right and 1.5 deg off
 *
 * The run logic below mirrors step_run() in app/app_fsm.c; keep them in step.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "golden_path.h"
#include "pure_pursuit.h"
#include "robot_config.h"
#include "tof_ray.h"
#include "vel_profile.h"

#define DT           0.01f
#define TOF_PERIOD   3          /* steps between samples of one sensor (30 ms) */
#define TOF_RANGE_CM 120.0f
#define MAX_CUBES    32

static const float k_mx[TOF_COUNT] = TOF_MOUNT_X_CM, k_my[TOF_COUNT] = TOF_MOUNT_Y_CM, k_ma[TOF_COUNT] = TOF_MOUNT_ANGLE_RAD;
static const uint16_t k_halt_mm[TOF_COUNT] = TOF_HALT_MM;

typedef struct { float x, y; } cube_t;

static float ray_cube(float px, float py, float dx, float dy, cube_t c)
{
    float tmin = 0.0f, tmax = 1e9f;
    const float p[2] = { px, py }, d[2] = { dx, dy }, lo[2] = { c.x - 5.0f, c.y - 5.0f }, hi[2] = { c.x + 5.0f, c.y + 5.0f };

    for (int k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (p[k] < lo[k] || p[k] > hi[k]) return -1.0f;
        } else {
            float t1 = (lo[k] - p[k]) / d[k], t2 = (hi[k] - p[k]) / d[k];
            if (t1 > t2) { float t = t1; t1 = t2; t2 = t; }
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return -1.0f;
        }
    }
    return tmin;
}

static float dist_cube(float x, float y, cube_t c)
{
    float dx = fmaxf(fmaxf(c.x - 5.0f - x, 0.0f), x - c.x - 5.0f);
    float dy = fmaxf(fmaxf(c.y - 5.0f - y, 0.0f), y - c.y - 5.0f);
    return hypotf(dx, dy);
}

static float wrap(float a)
{
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}

float wrap_pi(float a) { return wrap(a); }

int main(int argc, char **argv)
{
    cube_t cubes[MAX_CUBES];
    int n = 0;
    const float ox = 0.1f * g_path_origin_arena.x_mm, oy = 0.1f * g_path_origin_arena.y_mm;

    /* Placement error: the car believes it stands at (0, 0, 90 deg) but was
     * put down place_x cm to the right and place_th off. Seen from the car's
     * own frame that moves every cube the other way. */
    float place_x = argc >= 3 ? (float)atof(argv[1]) : 0.0f;
    float place_th = argc >= 3 ? (float)atof(argv[2]) * 0.0174533f : 0.0f;

    for (int i = 0; i < g_static_cube_count; i++) cubes[n++] = (cube_t){ 0.1f * g_static_cubes[i].x_mm, 0.1f * g_static_cubes[i].y_mm };
    int n_static = n;
    if (argc == 5) cubes[n++] = (cube_t){ (float)atof(argv[3]) - ox, (float)atof(argv[4]) - oy };
    for (int i = 0; i < n; i++) {
        float x = cubes[i].x - place_x, y = cubes[i].y, c = cosf(-place_th), s = sinf(-place_th);
        cubes[i] = (cube_t){ c * x - s * y, s * x + c * y };
    }

    pure_pursuit_t pp = { &g_golden_path, 0.0f };
    pure_pursuit_out_t out = { 0 };
    pose_t pose = { 0.0f, 0.0f, START_HEADING_RAD };      /* origin = the car at START */
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, max_xte = 0.0f, min_clear = 1e9f, t = 0.0f;
    float min_range[TOF_COUNT];
    unsigned streak = 0, false_unknown = 0;
    bool halted = false;

    for (int k = 0; k < TOF_COUNT; k++) min_range[k] = TOF_RANGE_CM;

    for (int step = 0; step < 12000 && !halted; step++, t += DT) {
        /* sensors: the nearest surface inside each cone */
        for (int k = 0; k < TOF_COUNT; k++) {
            if ((step + k) % TOF_PERIOD) continue;
            float c = cosf(pose.th), s = sinf(pose.th);
            float px = pose.x + c * k_mx[k] - s * k_my[k], py = pose.y + s * k_mx[k] + c * k_my[k];
            float best = TOF_RANGE_CM;
            for (int f = -4; f <= 4; f++) {
                float ang = pose.th + k_ma[k] + (float)f * (TOF_HALF_FOV_RAD / 4.0f);
                float dx = cosf(ang), dy = sinf(ang);
                for (int i = 0; i < n; i++) {
                    float r = ray_cube(px, py, dx, dy, cubes[i]);
                    if (r >= 0.0f && r < best) best = r;
                }
            }
            if (best < min_range[k]) min_range[k] = best;
            /* on_tof_sample() + safety_guard_tof_update(): TOF_HALT_SAMPLES close readings in a row */
            uint16_t mm = best < TOF_RANGE_CM ? (uint16_t)(best * 10.0f) : 0xFFFFU;
            bool unknown = mm < TOF_UNKNOWN_HALT_MM && !tof_ray_hits_static(&pose, (uint8_t)k, mm);
            if (unknown && n == n_static) false_unknown++;
            if (mm < k_halt_mm[k] || unknown) {
                if (++streak >= TOF_HALT_SAMPLES) halted = true;
            } else if (k == TOF_COUNT - 1) {
                streak = 0;
            }
        }

        float cur_v = fabsf(v_cmd);
        float lookahead = LOOKAHEAD_MIN_CM + LOOKAHEAD_KV_S * cur_v;
        if (lookahead > LOOKAHEAD_MAX_CM) lookahead = LOOKAHEAD_MAX_CM;
        if (lookahead < LOOKAHEAD_MIN_CM) lookahead = LOOKAHEAD_MIN_CM;
        pure_pursuit_update(&pp, &pose, lookahead, v_cmd, &out);
        if (out.cross_track > max_xte) max_xte = out.cross_track;
        for (int i = 0; i < n; i++) {
            float d = dist_cube(pose.x, pose.y, cubes[i]);
            if (d < min_clear) min_clear = d;
        }
        if (out.done) break;

        float v_target = vel_profile_limit(pp.path, out.s, CRUISE_SPEED_CMS, DECEL_CMS2, A_LAT_MAX_CMS2);
        v_cmd = vel_profile_ramp(v_cmd, v_target, ACCEL_CMS2, DECEL_CMS2, DT);
        float vc = v_cmd, wc;
        if (fabsf(out.heading_err) > PIVOT_HEADING_ERR_RAD) {
            vc = v_cmd = 0.0f;
            wc = out.heading_err > 0.0f ? PIVOT_OMEGA_RADS : -PIVOT_OMEGA_RADS;
        } else {
            wc = vc * out.curvature;
            if (fabsf(wc) > OMEGA_MAX_RADS) { wc = wc > 0.0f ? OMEGA_MAX_RADS : -OMEGA_MAX_RADS; vc = v_cmd = wc / out.curvature; }
        }

        /* plant: 50 ms first-order wheel response */
        v += (vc - v) * (DT / 0.05f);
        w += (wc - w) * (DT / 0.05f);
        pose.x += v * cosf(pose.th) * DT;
        pose.y += v * sinf(pose.th) * DT;
        pose.th = wrap(pose.th + w * DT);
    }

    printf("start (0,0) = arena (%.1f, %.1f) cm, path %.0f cm, %d static cube(s)%s\n", (double)ox, (double)oy,
           (double)path_length_cm(&g_golden_path), n_static, n > n_static ? " + 1 extra" : "");
    printf("%s  t=%.1fs  s=%.0fcm  end pose (%.1f, %.1f) cm  xte=%.1fcm  centre-to-cube=%.1fcm\n",
           halted ? "ToF HALT" : out.done ? "FINISHED" : "TIMEOUT", (double)t, (double)out.s, (double)pose.x, (double)pose.y,
           (double)max_xte, (double)min_clear);
    if (halted) {
        /* Nose-to-cube gap left when the guard fires, and the room a DECEL_CMS2 stop needs. */
        float gap = 1e9f;
        for (int i = n_static; i < n; i++) gap = fminf(gap, dist_cube(pose.x + 6.3f * cosf(pose.th), pose.y + 6.3f * sinf(pose.th), cubes[i]));
        printf("  at the halt: v=%.0f cm/s, nose-to-cube %.1f cm, stopping distance %.1f cm\n", (double)v, (double)gap,
               (double)(v * v / (2.0f * DECEL_CMS2)));
    }
    printf("closest ToF return (mm) / halt threshold:");
    for (int k = 0; k < TOF_COUNT; k++) printf("  %d/%u", (int)(min_range[k] * 10.0f), k_halt_mm[k]);
    printf("   static returns taken for unknown: %u\n", false_unknown);

    /* Body half width is 4.1 cm: anything under that is a collision. */
    bool ok = n > n_static ? (halted || out.done) && min_clear >= 4.6f : out.done && !halted && min_clear >= 4.6f;
    printf("%s\n", ok ? "OK" : "FAIL");
    return ok ? 0 : 1;
}

``

## FILE: firmware/tools\test_link.c
``c
/* Host unit test for the ground-station link: fmt.c, link.c and params.c,
 * compiled for the PC exactly as they run on the robot (no hardware needed).
 * Checksum vectors were computed independently in Python (tools/mm_link.py).
 *
 *   cd firmware
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Iapp -Icontrol -Idrivers tools/test_link.c
 *       app/fmt.c app/link.c control/params.c -lm -o build/test_link
 *   build/test_link
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fmt.h"
#include "link.h"
#include "params.h"

static int s_fail, s_pass;
static char s_tx[512];
static size_t s_tx_len;

/* Stand-in for the UART: capture what link_send() would transmit. */
void hc05_write(const char *data, size_t len)
{
    if (s_tx_len + len < sizeof s_tx) {
        memcpy(s_tx + s_tx_len, data, len);
        s_tx_len += len;
        s_tx[s_tx_len] = '\0';
    }
}

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (cond) {                                         \
            s_pass++;                                       \
        } else {                                            \
            s_fail++;                                       \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);     \
            printf(__VA_ARGS__);                            \
            printf("\n");                                   \
        }                                                   \
    } while (0)

static void check_fmt(const char *want, const char *f, ...)
{
    char got[64];
    va_list ap;

    va_start(ap, f);
    fmt_vsnprintf(got, sizeof got, f, ap);
    va_end(ap);
    CHECK(strcmp(got, want) == 0, "fmt \"%s\": got \"%s\", want \"%s\"", f, got, want);
}

static void test_fmt(void)
{
    char small[6];

    check_fmt("42", "%d", 42);
    check_fmt("-42", "%d", -42);
    check_fmt("-2147483648", "%ld", (long)(-2147483647L - 1L));
    check_fmt("4294967295", "%lu", 4294967295UL);
    check_fmt("0x1F", "0x%X", 31U);
    check_fmt("ff", "%x", 255U);
    check_fmt("007", "%03d", 7);
    check_fmt("-07", "%03d", -7);
    check_fmt("  7", "%3u", 7U);
    check_fmt("a,b c%", "%c,%s %s%%", 'a', "b", "c");
    check_fmt("12.5s", "%lu.%lus", 12UL, 5UL);    /* app_fsm prints tenths this way */

    int n = fmt_snprintf(small, sizeof small, "%s", "abcdefgh");
    CHECK(n == 8 && strcmp(small, "abcde") == 0, "truncation: n=%d buf=\"%s\"", n, small);
}

/* Feed a whole string; return the result of the last byte. */
static link_rx_t feed(const char *s, uint32_t now, link_cmd_t *cmd)
{
    link_rx_t r = LINK_RX_PASS;

    for (; *s != '\0'; s++) {
        r = link_rx_byte((uint8_t)*s, now, cmd);
    }
    return r;
}

static void test_rx(void)
{
    link_cmd_t c;

    link_reset();
    CHECK(link_checksum("PING", 4) == 0x10, "checksum PING");
    CHECK(link_checksum("SET,KP,0.05", 11) == 0x42, "checksum SET");

    CHECK(link_rx_byte('W', 0, &c) == LINK_RX_PASS, "drive key passes through");

    CHECK(feed("$PING*10\n", 0, &c) == LINK_RX_LINE, "ping line");
    CHECK(c.argc == 1 && strcmp(c.argv[0], "PING") == 0 && c.has_checksum && c.checksum_ok, "ping parsed");

    /* The checksum covers the bytes as sent: lower-case "set" flips bit 0x20
     * three times, so 0x42 becomes 0x62. */
    CHECK(feed("$set,KP,0.05*62\r", 0, &c) == LINK_RX_LINE, "set line, CR terminated");
    CHECK(c.argc == 3 && strcmp(c.argv[0], "SET") == 0 && strcmp(c.argv[1], "KP") == 0 &&
          strcmp(c.argv[2], "0.05") == 0 && c.checksum_ok, "set parsed, command upper-cased");
    feed("$set,KP,0.05*42\n", 0, &c);
    CHECK(!c.checksum_ok, "checksum of the upper-cased text is not accepted for lower-case input");

    feed("$PING*11\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "wrong checksum rejected");
    feed("$PING*1\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "one hex digit rejected");
    feed("$PING*10X\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "trailing garbage rejected");
    feed("$PING*1g\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "non-hex rejected");
    feed("$STOP\n", 0, &c);
    CHECK(c.argc == 1 && !c.has_checksum, "missing checksum flagged");
    feed("$GET*56\n", 0, &c);
    CHECK(c.checksum_ok, "GET");
    feed("$tlm,50*5c\n", 0, &c);
    CHECK(c.checksum_ok && strcmp(c.argv[1], "50") == 0, "lower-case hex digits accepted");

    /* A new '$' restarts the line: the garbage before it is discarded. */
    CHECK(feed("$GARB$PING*10\n", 0, &c) == LINK_RX_LINE && c.checksum_ok && strcmp(c.argv[0], "PING") == 0,
          "restart on '$'");

    /* A stray '$' must not swallow drive keys forever. */
    link_reset();
    link_rx_byte('$', 0, &c);
    CHECK(link_rx_byte('W', 10, &c) == LINK_RX_BUSY, "inside a line: consumed");
    CHECK(link_rx_byte('W', 10 + LINK_LINE_TIMEOUT_MS + 1, &c) == LINK_RX_PASS, "timed-out line releases keys");

    /* Over-long lines come back as malformed, not truncated commands. */
    char longline[LINK_LINE_MAX + 20];
    memset(longline, 'A', sizeof longline);
    longline[0] = '$';
    longline[sizeof longline - 2] = '\n';
    longline[sizeof longline - 1] = '\0';
    CHECK(feed(longline, 0, &c) == LINK_RX_LINE && c.argc == 0, "overflow -> argc 0");

    feed("$\n", 0, &c);
    CHECK(c.argc == 0, "empty line -> argc 0");

    feed("$A,B,C,D,E,F,G,H*00\n", 0, &c);
    CHECK(c.argc == LINK_MAX_ARGS, "argument count capped (%u)", c.argc);
}

static void test_send(void)
{
    s_tx_len = 0;
    link_send("ACK,PING,%lu", 1234UL);
    CHECK(strcmp(s_tx, "$ACK,PING,1234*5D\n") == 0, "framing: got \"%s\"", s_tx);

    s_tx_len = 0;
    link_send("T,%d,%d,%d", 1, 2, 3);
    CHECK(strcmp(s_tx, "$T,1,2,3*48\n") == 0, "framing T: got \"%s\"", s_tx);

    /* Round trip: what the robot sends, the robot's own parser accepts. */
    link_cmd_t c;
    link_reset();
    CHECK(feed(s_tx, 0, &c) == LINK_RX_LINE && c.checksum_ok && c.argc == 4, "round trip");

    /* Oversized bodies are truncated but still framed with a valid checksum. */
    char big[200];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    s_tx_len = 0;
    link_send("%s", big);
    size_t n = strlen(s_tx);
    CHECK(n == 1 + 120 + 4 && s_tx[n - 1] == '\n' && s_tx[n - 4] == '*', "truncated frame (len %zu)", n);
}

static void test_numbers(void)
{
    float v;
    uint32_t u;
    char buf[24];

    CHECK(link_parse_float("0.045", &v) && fabsf(v - 0.045f) < 1e-7f, "0.045");
    CHECK(link_parse_float("-1.5", &v) && v == -1.5f, "-1.5");
    CHECK(link_parse_float("+28", &v) && v == 28.0f, "+28");
    CHECK(link_parse_float(".5", &v) && v == 0.5f, ".5");
    CHECK(link_parse_float("3.", &v) && v == 3.0f, "3.");
    CHECK(link_parse_float("0.0645000001", &v) && fabsf(v - 0.0645f) < 1e-6f, "extra decimals ignored");
    CHECK(!link_parse_float("", &v), "empty");
    CHECK(!link_parse_float("-", &v), "sign only");
    CHECK(!link_parse_float(".", &v), "dot only");
    CHECK(!link_parse_float("1e3", &v), "exponent rejected");
    CHECK(!link_parse_float("1.2.3", &v), "two dots");
    CHECK(!link_parse_float("nan", &v), "nan");
    CHECK(!link_parse_float("99999999999", &v), "huge");

    CHECK(link_parse_uint("100", &u) && u == 100U, "uint 100");
    CHECK(!link_parse_uint("-1", &u) && !link_parse_uint("", &u) && !link_parse_uint("12a", &u), "uint junk");
    CHECK(!link_parse_uint("99999999999", &u), "uint overflow");

    link_format_float(buf, sizeof buf, 0.045f);
    CHECK(strcmp(buf, "0.04500") == 0, "format 0.045 -> %s", buf);
    link_format_float(buf, sizeof buf, -1.25f);
    CHECK(strcmp(buf, "-1.25000") == 0, "format -1.25 -> %s", buf);
    link_format_float(buf, sizeof buf, 28.0f);
    CHECK(strcmp(buf, "28.00000") == 0, "format 28 -> %s", buf);
    link_format_float(buf, sizeof buf, 0.0645f);
    CHECK(strcmp(buf, "0.06450") == 0, "format 0.0645 -> %s", buf);
}

static void test_params(void)
{
    float v, lo, hi;

    params_reset();
    CHECK(params_get("kp", &v) && v == 0.045f, "default KP, case-insensitive");
    CHECK(params_set("KP", 0.06f) && params()->pid_kp == 0.06f, "set KP");
    CHECK(!params_set("KP", -0.1f) && params()->pid_kp == 0.06f, "below range rejected, value kept");
    CHECK(!params_set("KP", 5.0f), "above range rejected");
    CHECK(!params_set("KP", NAN), "NaN rejected");
    CHECK(!params_set("NOPE", 1.0f) && !params_get("NOPE", &v), "unknown name");
    CHECK(params_range("CRUISE", &lo, &hi) && lo == 0.0f && hi == 80.0f, "range lookup");
    params_reset();
    CHECK(params()->pid_kp == 0.045f, "reset restores defaults");

    /* Every table entry must be reachable by name and start inside its range. */
    for (uint8_t i = 0; i < params_count(); i++) {
        CHECK(params_get(params_name(i), &v) && params_range(params_name(i), &lo, &hi) && v >= lo && v <= hi,
              "param %s default %g outside [%g, %g]", params_name(i), (double)v, (double)lo, (double)hi);
    }
}

int main(void)
{
    test_fmt();
    test_rx();
    test_send();
    test_numbers();
    test_params();
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}

``

## FILE: firmware/tools\test_path_smooth.c
``c
/* Host test for navigation/path_smooth.c (no hardware, no bsp.h).
 *   gcc -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -O2 \
 *       -Inavigation -Icontrol -Iapp tools/test_path_smooth.c \
 *       navigation/path_smooth.c navigation/golden_path.c control/vel_profile.c \
 *       -lm -o test_path_smooth
 */
#include <math.h>
#include <stdio.h>

#include "golden_path.h"
#include "path_smooth.h"
#include "vel_profile.h"

static int failures;

#define CHECK(cond, msg)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAIL: %s\n", msg);                       \
            failures++;                                      \
        }                                                    \
    } while (0)

/* distance from (px, py) to the segment a-b */
static float dist_seg(float px, float py, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay;
    float l2 = dx * dx + dy * dy;
    float u = l2 > 1e-9f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.0f;

    if (u < 0.0f) {
        u = 0.0f;
    } else if (u > 1.0f) {
        u = 1.0f;
    }
    dx = px - (ax + u * dx);
    dy = py - (ay + u * dy);
    return sqrtf(dx * dx + dy * dy);
}

/* --- route: 30 north, 90L, 30 east, 45L, 40 diagonal, 90R, 40 at -45 deg --- */
static const path_pt_t wp1[] = {
    { 0, 0 }, { 0, 300 }, { 300, 300 }, { 583, 583 }, { 866, 300 },
};

static void test_full_radius(void)
{
    static path_smooth_t sm;
    static const uint8_t ckpt_idx[] = { 1U, 3U };
    int arc_pts = 0;

    if (!path_smooth_build(&sm, wp1, 5U, 20U, 8.0f, ckpt_idx, 2U)) {
        CHECK(false, "build route 1");
        return;
    }
    const path_t *p = &sm.path;
    float len = path_length_cm(p);

    /* spacing: the 1 mm storage grid quantises 45 deg legs (gaps 1.98 to
     * 2.12 cm, exactly like the checked-in golden table) and arc chords run
     * slightly short of the 2 cm arc step; the final gap closes the path. */
    for (uint16_t i = 0; i + 1U < p->n; i++) {
        float dx = 0.1f * (float)(p->pts[i + 1U].x_mm - p->pts[i].x_mm);
        float dy = 0.1f * (float)(p->pts[i + 1U].y_mm - p->pts[i].y_mm);
        float d = sqrtf(dx * dx + dy * dy);

        if (i + 2U == p->n) {
            CHECK(d <= 2.05f, "final gap <= step");
        } else {
            CHECK(fabsf(d - 2.0f) <= 0.15f, "sample spacing 2 cm on the mm grid");
        }
    }

    /* length: the emitter walks 132.82 true cm; (n-1)*step quantises it */
    CHECK(fabsf(len - 132.82f) <= 1.5f, "filleted length 132.82 cm");

    /* arc samples (vmax baked < 255): the integer-mm table makes a single
     * circumcircle read noisy, so assert the MEAN curvature over interior
     * samples and the conservative path_vmax_at envelope instead */
    float ksum = 0.0f;
    int interior = 0;
    for (uint16_t i = 1U; i + 1U < p->n; i++) {
        if (p->vmax_cms[i] >= 255U) {
            continue;
        }
        arc_pts++;
        CHECK(p->vmax_cms[i] >= 50U && p->vmax_cms[i] <= 53U, "baked arc vmax = sqrt(350*8)");
        if (p->vmax_cms[i - 1U] < 255U && p->vmax_cms[i + 1U] < 255U) {
            float k = fabsf(path_curv_at(p, i));

            CHECK(k > 0.02f, "interior arc sample is curved");
            ksum += k;
            interior++;
        }
    }
    CHECK(arc_pts >= 12, "all three arcs sampled");
    CHECK(interior >= 8, "interior arc samples present");
    float kmean = ksum / (float)interior;
    CHECK(fabsf(kmean - 0.125f) <= 0.0125f, "mean arc curvature 1/8 +/- 10%%");
    /* the conservative envelope at the corner apex */
    float v350 = path_vmax_at(p, 28.0f, 350.0f);
    float v100 = path_vmax_at(p, 28.0f, 100.0f);
    CHECK(v350 > 43.0f && v350 <= 52.5f, "apex cap ~52 cm/s at a_lat=350");
    CHECK(v100 > 23.0f && v100 < 32.0f, "apex cap ~28.3 cm/s at a_lat=100");
    /* straights keep the table limit */
    CHECK(path_vmax_at(p, 5.0f, 350.0f) == 255.0f, "straight: unlimited table vmax");

    /* geometry fit: nothing strays more than r*(sqrt2-1) off the polyline */
    for (uint16_t i = 0; i < p->n; i++) {
        float x = 0.1f * (float)p->pts[i].x_mm, y = 0.1f * (float)p->pts[i].y_mm;
        float best = 1e9f;

        for (unsigned j = 0U; j + 1U < 5U; j++) {
            float d = dist_seg(x, y, 0.1f * (float)wp1[j].x_mm, 0.1f * (float)wp1[j].y_mm,
                               0.1f * (float)wp1[j + 1U].x_mm, 0.1f * (float)wp1[j + 1U].y_mm);
            if (d < best) {
                best = d;
            }
        }
        CHECK(best <= 3.4f, "arc stays within r*(sqrt2-1) of the polyline");
    }

    /* G1: heading turns at most step/R between neighbours */
    for (uint16_t i = 0; i + 2U < p->n; i++) {
        float a1 = atan2f((float)(p->pts[i + 1U].y_mm - p->pts[i].y_mm),
                          (float)(p->pts[i + 1U].x_mm - p->pts[i].x_mm));
        float a2 = atan2f((float)(p->pts[i + 2U].y_mm - p->pts[i + 1U].y_mm),
                          (float)(p->pts[i + 2U].x_mm - p->pts[i + 1U].x_mm));
        float da = fabsf(a2 - a1);

        if (da > 3.14159f) {
            da = 6.28318f - da;
        }
        CHECK(da <= 0.40f, "G1 heading step <= 2cm/8cm + mm rounding");
    }

    /* checkpoints: monotonic, corner 1 lands mid-arc around s = 27 cm */
    CHECK(sm.n_ckpt == 2U, "both checkpoints recorded");
    CHECK(sm.ckpt_s_mm[0] >= 2400U && sm.ckpt_s_mm[0] <= 3200U, "corner-1 ckpt ~2700 mm");
    CHECK(sm.ckpt_s_mm[1] > sm.ckpt_s_mm[0], "checkpoints monotonic");

    /* the profile: braking starts ~5 cm before the 22 cm arc (60 -> 46.9
     * needs (60^2-46.9^2)/(2*80) = 8.8 cm), inside the corner the cap owns */
    float s_arc = 0.01f * (float)sm.ckpt_s_mm[0];
    float v = vel_profile_limit(p, s_arc - 8.0f, 60.0f, 80.0f, 350.0f);

    CHECK(v < 54.0f, "profile brakes before the corner (60 -> ~50)");
    v = vel_profile_limit(p, s_arc - 2.0f, 60.0f, 80.0f, 350.0f);
    CHECK(v < 46.0f, "inside the corner: cap ~44.8 at a_lat=350");
    v = vel_profile_limit(p, s_arc - 2.0f, 60.0f, 80.0f, 100.0f);
    CHECK(v < 25.0f, "inside the corner: cap ~23.9 at a_lat=100");

    printf("route 1: %u pts, len %.2f cm, %d arc samples, apex cap %.1f/%.1f cm/s, ckpt %u/%u mm\n",
           (unsigned)p->n, (double)len, arc_pts, (double)v350, (double)v100,
           (unsigned)sm.ckpt_s_mm[0], (unsigned)sm.ckpt_s_mm[1]);
}

/* --- short legs: the radius must shrink, not overlap the neighbours ------- */
static const path_pt_t wp2[] = {
    { 0, 0 }, { 0, 50 }, { 50, 50 },
};

static void test_shrunk_radius(void)
{
    static path_smooth_t sm;

    if (!path_smooth_build(&sm, wp2, 3U, 20U, 8.0f, NULL, 0U)) {
        CHECK(false, "build route 2");
        return;
    }
    int arc_pts = 0, interior = 0;
    float ksum = 0.0f;

    for (uint16_t i = 1U; i + 1U < sm.path.n; i++) {
        float k = fabsf(path_curv_at(&sm.path, i));

        if (k > 0.02f) {
            arc_pts++;
            if (fabsf(path_curv_at(&sm.path, i - 1U)) > 0.02f &&
                fabsf(path_curv_at(&sm.path, i + 1U)) > 0.02f) {
                interior++;
                ksum += k;
            }
        }
    }
    CHECK(arc_pts >= 2, "shrunk arc sampled");
    CHECK(interior >= 2, "shrunk arc interior sampled");
    float k = ksum / (float)interior;
    CHECK(fabsf(k - 0.2f) <= 0.01f, "shrunken radius = 5.0 cm (kappa 0.2)");
    printf("route 2: %u pts, shrunken arc kappa %.3f 1/cm\n", (unsigned)sm.path.n, (double)k);
}

/* --- degenerate inputs rejected, no crash --------------------------------- */
static void test_rejects(void)
{
    static path_smooth_t sm;
    static const path_pt_t one[] = { { 0, 0 } };
    static const path_pt_t dup[] = { { 0, 0 }, { 0, 0 }, { 500, 500 } };

    CHECK(!path_smooth_build(NULL, wp1, 5U, 20U, 8.0f, NULL, 0U), "NULL out rejected");
    CHECK(!path_smooth_build(&sm, one, 1U, 20U, 8.0f, NULL, 0U), "single point rejected");
    CHECK(!path_smooth_build(&sm, dup, 3U, 20U, 8.0f, NULL, 0U), "repeated waypoint rejected");
    CHECK(!path_smooth_build(&sm, wp1, 5U, 0U, 8.0f, NULL, 0U), "zero step rejected");
    CHECK(!path_smooth_build(&sm, wp1, 5U, 20U, 0.1f, NULL, 0U), "tiny radius rejected");
}

int main(void)
{
    test_full_radius();
    test_shrunk_radius();
    test_rejects();

    if (failures == 0) {
        printf("test_path_smooth: ALL PASS\n");
        return 0;
    }
    printf("test_path_smooth: %d FAILURE(S)\n", failures);
    return 1;
}

``

