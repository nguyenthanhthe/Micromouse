#include "app_fsm.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "drv8833.h"
#include "golden_path.h"
#include "hc05.h"
#include "mpu6050.h"
#include "odometry.h"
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

typedef enum { ST_ARMED, ST_START_DELAY, ST_RUN, ST_RECOVERY, ST_FINISHED, ST_MANUAL } state_t;

static state_t s_state;
static uint32_t s_state_ms;          /* time spent in the current state */

/* Run 2 */
static pure_pursuit_t s_pp = { &g_golden_path, 0.0f };
static float s_v_cmd;
static uint32_t s_run_t0_ms, s_release_ms;
static pose_t s_start_pose;
static bool s_resume;
static uint8_t s_ckpt;
static bool s_wait_release;

/* Run 1 */
static float s_manual_speed = MANUAL_SPEED_CMS;
static uint32_t s_manual_t0_ms, s_manual_cmd_ms;
static bool s_manual_moving;

static uint32_t s_last_ms, s_last_step_ms, s_telemetry_ms;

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
    ui_clear_presses();
    set_state(ST_ARMED);
    hc05_printf("# ARMED: calibrating, press START to run, MODE for manual mapping\n");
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
    ui_led_blink(100, 900);
    ui_clear_presses();
    set_state(ST_MANUAL);
    hc05_printf("# MANUAL: W/A/S/D drive, Space stop, 1-9 speed, X finish, M return\n");
}

static void begin_run(bool resume)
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
        float s = 0.1f * (float)path->ckpt_s_mm[s_ckpt];
        path_point_at(path, s, &s_start_pose.x, &s_start_pose.y);
        s_start_pose.th = path_heading_at(path, s);
        s_pp.s = s;
        hc05_printf("# RESUME from part line %u\n", s_ckpt);
    }
    s_release_ms = 0;
    ui_led_blink(50, 50);
    set_state(ST_START_DELAY);
}

static void enter_recovery(const char *why)
{
    const path_t *path = s_pp.path;

    control_task_set_mode(CONTROL_COAST);
    control_task_set_twist(0.0f, 0.0f);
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
    ui_led_count((uint8_t)(s_ckpt + 1U));
    set_state(ST_RECOVERY);
    hc05_printf("# RECOVERY (%s): put the car just past part line %u, MODE = next line, START = resume\n", why, s_ckpt);
}

/* ------------------------------------------------------------------------ */
static void step_armed(void)
{
    itr1502_calibration_feed();
    if (sensor_hub_gyro_ready()) {
        ui_led_solid(true);
    } else {
        ui_led_blink(500, 500);
    }
    if (ui_pressed(BTN_START)) {
        begin_run(false);
    } else if (ui_pressed(BTN_MODE)) {
        enter_manual();
    }
}

static void step_start_delay(void)
{
    /* Wait for the finger to leave the button, then a short settle time. */
    s_release_ms = ui_is_down(BTN_START) ? 0U : s_release_ms + STEP_MS;
    if (s_release_ms < START_DELAY_MS) {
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
    ui_led_blink(100, 100);
    ui_clear_presses();
    set_state(ST_RUN);
}

static void step_run(void)
{
    pure_pursuit_out_t out;
    pose_t pose;

    if (ui_pressed(BTN_START) || ui_pressed(BTN_MODE)) {
        enter_recovery("button");
        return;
    }
    if (sensor_hub_picked_up()) {
        enter_recovery("picked up");
        return;
    }
    if (safety_guard_tof_gave_up()) {
        enter_recovery("blocked");
        return;
    }

    odom_get(&pose);
    /* Argon: Adaptive lookahead scales with speed: tight in curves (7.5cm) to prevent corner-cutting,
     * longer at speed (up to 12cm) for straight stability. */
    float cur_v = fabsf(s_v_cmd);
    float lookahead = LOOKAHEAD_MIN_CM + LOOKAHEAD_KV_S * cur_v;
    if (lookahead > LOOKAHEAD_MAX_CM) {
        lookahead = LOOKAHEAD_MAX_CM;
    } else if (lookahead < LOOKAHEAD_MIN_CM) {
        lookahead = LOOKAHEAD_MIN_CM;
    }
    pure_pursuit_update(&s_pp, &pose, lookahead, &out);
    const path_t *path = s_pp.path;

    if (out.done) {
        uint32_t t = bsp_millis() - s_run_t0_ms;
        control_task_set_mode(CONTROL_BRAKE);
        safety_guard_arm(false, false);
        ui_led_solid(true);
        set_state(ST_FINISHED);
        hc05_printf("# FINISH t=%lu.%lus line_events=%u tof_events=%u\n", (unsigned long)(t / 1000U),
                    (unsigned long)(t % 1000U / 100U), safety_guard_line_events(), safety_guard_tof_events());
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

    float v_target = vel_profile_limit(path, out.s, CRUISE_SPEED_CMS, DECEL_CMS2);
    s_v_cmd = vel_profile_ramp(s_v_cmd, v_target, ACCEL_CMS2, DECEL_CMS2, STEP_DT);

    float v = s_v_cmd, w;
    if (fabsf(out.heading_err) > PIVOT_HEADING_ERR_RAD) {
        /* Pointing well away from the path (e.g. after a resume): turn in place. */
        v = s_v_cmd = 0.0f;
        w = out.heading_err > 0.0f ? PIVOT_OMEGA_RADS : -PIVOT_OMEGA_RADS;
    } else {
        w = v * out.curvature;
        if (fabsf(w) > OMEGA_MAX_RADS) {
            w = w > 0.0f ? OMEGA_MAX_RADS : -OMEGA_MAX_RADS;
            v = s_v_cmd = w / out.curvature;
        }
    }
    control_task_set_twist(v, w);

    if (bsp_millis() - s_telemetry_ms >= 200U) {
        s_telemetry_ms = bsp_millis();
        hc05_printf("R,%lu,%d,%d,%d,%d,%d,%d\n", (unsigned long)(bsp_millis() - s_run_t0_ms), mm(out.s),
                    mm(pose.x), mm(pose.y), cdeg(pose.th), mm(out.cross_track), mm(v));
    }
}

static void step_recovery(void)
{
    if (s_wait_release) {
        if (!ui_is_down(BTN_START) && !ui_is_down(BTN_MODE)) {
            s_wait_release = false;
            ui_clear_presses();
        }
        return;
    }
    if (ui_pressed(BTN_MODE)) {
        s_ckpt = (uint8_t)((s_ckpt + 1U) % g_path_num_checkpoints);
        ui_led_count((uint8_t)(s_ckpt + 1U));
        hc05_printf("# part line %u\n", s_ckpt);
    }
    if (ui_pressed(BTN_START)) {
        begin_run(true);
    }
}

static void step_finished(void)
{
    if (s_state_ms >= 1000U) {
        control_task_set_mode(CONTROL_COAST);
    }
    if (ui_pressed(BTN_MODE)) {
        enter_armed();
    }
}

static void step_manual(void)
{
    uint32_t now = bsp_millis();

    if (ui_pressed(BTN_MODE)) {
        enter_armed();
        return;
    }
    if (MANUAL_CMD_TIMEOUT_MS != 0U && s_manual_moving && now - s_manual_cmd_ms > MANUAL_CMD_TIMEOUT_MS) {
        control_task_set_twist(0.0f, 0.0f);     /* link lost: stop */
        s_manual_moving = false;
    }
    if (now - s_telemetry_ms >= 100U) {
        const uint16_t *d = sensor_hub_tof_ranges();
        pose_t pose;

        s_telemetry_ms = now;
        odom_get(&pose);
        hc05_printf("P,%lu,%d,%d,%d,%u,%u,%u,%u,%u,%u\n", (unsigned long)(now - s_manual_t0_ms), mm(pose.x), mm(pose.y),
                    cdeg(pose.th), d[0], d[1], d[2], d[3], itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT));
    }
}

static void manual_command(char c)
{
    float v = 0.0f, w = 0.0f;

    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= '1' && c <= '9') {
        s_manual_speed = MANUAL_SPEED_CMS * (float)(c - '0') / 5.0f;
        return;
    }
    switch (c) {
    case 'W': v = s_manual_speed; break;
    case 'S': v = -s_manual_speed; break;
    case 'A': w = MANUAL_TURN_RADS; break;
    case 'D': w = -MANUAL_TURN_RADS; break;
    case 'Q': v = s_manual_speed; w = MANUAL_TURN_RADS * 0.6f; break;
    case 'E': v = s_manual_speed; w = -MANUAL_TURN_RADS * 0.6f; break;
    case 'Z': v = -s_manual_speed; w = MANUAL_TURN_RADS * 0.6f; break;
    case 'C': v = -s_manual_speed; w = -MANUAL_TURN_RADS * 0.6f; break;
    case ' ': break;                             /* brake / stop */
    case 'M': enter_armed(); return;             /* remote exit to ARMED */
    case 'X': {
        uint32_t t = bsp_millis() - s_manual_t0_ms;
        hc05_printf("# MAPPING DONE t=%lu.%lus\n", (unsigned long)(t / 1000U), (unsigned long)(t % 1000U / 100U));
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

    hc05_printf("# state=%d vbat=%dmV imu=%d gyro_ready=%d tof_mask=0x%X d=%u,%u,%u,%u line=%u,%u thr=%u i2c_err=%lu hse=%d\n",
                (int)s_state, (int)lroundf(sensor_hub_vbat() * 1000.0f), sensor_hub_imu_ok(), sensor_hub_gyro_ready(),
                sensor_hub_tof_present_mask(), d[0], d[1], d[2], d[3], itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT),
                itr1502_threshold(), (unsigned long)bsp_i2c_error_count(), bsp_clock_is_hse());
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
        hc05_printf("O,%u,%d,%d\n", sensor, mm(x), mm(y));
    }
}

/* ------------------------------------------------------------------------ */
void app_init(void)
{
    drv8833_init();
    itr1502_init();
    hc05_init();
    safety_guard_init();
    ui_led_solid(true);
    bsp_led_set(true);
    hc05_printf("\n# Mircomouse firmware (" __DATE__ " " __TIME__ ")\n");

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

    s_last_ms = s_last_step_ms = bsp_millis();
    if (bsp_btn_mode_down()) {
        enter_manual();          /* MODE held at power-up: straight into Run-1 mapping */
    } else {
        enter_armed();
    }
}

void app_loop(void)
{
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

    for (int c = hc05_read(); c >= 0; c = hc05_read()) {
        if (c == '?') {
            print_status();
        } else if (s_state == ST_MANUAL) {
            manual_command((char)c);
        } else if (s_state == ST_ARMED && (c == 'm' || c == 'M')) {
            enter_manual();
        }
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
    }

    if (s_state != ST_RUN && s_state != ST_MANUAL && now - s_telemetry_ms >= 1000U) {
        s_telemetry_ms = now;
        if (sensor_hub_vbat() > 5.0f && sensor_hub_vbat() < VBAT_LOW_V) {
            hc05_printf("# WARNING: battery low %dmV\n", (int)lroundf(sensor_hub_vbat() * 1000.0f));
        }
    }
}
