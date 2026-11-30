#include "app_fsm.h"

#include <math.h>
#include <string.h>

#include "bsp.h"
#include "binlink.h"
#include "control_task.h"
#include "drv8833.h"
#include "golden_path.h"
#include "hm10.h"
#include "link.h"
#include "mpu6050.h"
#include "nav_bridge.h"
#include "odometry.h"
#include "params.h"
#include "path_rec.h"
#include "path_smooth.h"
#include "pure_pursuit.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "sensor_hub.h"
#include "itr1502.h"
#include "tof_ray.h"
#include "ui.h"
#include "vel_profile.h"
#include "vl53l0x.h"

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

/* On-chip dynamic replan (A*, main loop only): when the ToF guard gives up
 * on a blocked stretch, plan around whatever the sensors marked and keep
 * running. The RAM path table lives here; the grid itself lives in
 * nav_bridge.cpp. */
#define NAV_MAX_REPLANS 3U
static path_smooth_t s_replan;
static uint8_t s_replan_count;
static bool s_grid_ready;            /* static cubes rasterized at least once */

/* Run-2 early bypass: a forward return at BYPASS_MIN_MM..BYPASS_MAX_MM that
 * no published cube explains, confirmed on BYPASS_CONFIRM_SAMPLES samples in
 * a row and landing on a candidate spot, is the drawn random cube still far
 * away. Swap the tracker onto its pre-computed bypass while the car keeps
 * rolling - the 110 mm unknown-halt of the guard never fires, so nothing
 * brakes. Runs in the main loop (sensor_hub_poll and the tracker step share
 * the app_loop context); s_pp has no ISR reader. */
#define BYPASS_MIN_MM          150U   /* nearer than this the guard owns it */
#define BYPASS_MAX_MM          450U   /* horizontal 4 ToF see 10 cm cubes cleanly out to ~45-60 cm */
#define BYPASS_CONFIRM_SAMPLES 4U     /* ~80 ms stationary confirm (fast rolling bypass & A* trigger) */
#define DET_SPOT_TOL_CM        5.0f   /* max hit drift between samples of the same obstacle */
#define DET_WING_MIN_X_CM      115.0f /* arena X: right wing (O4/O5), never O1-O3 or #13 */
#define DET_APPROACH_MIN_X_CM  100.0f /* arena X: car approaching right wing */
#define DET_CLOSE_PARK_CM      18.0f  /* park & pivot in place before rolling when obstacle is this close */
#define REPLAN_PIVOT_RAD       0.70f  /* ~40 deg: face A* detour before accelerating (zero swing into T14/T15) */
#define BYPASS_JOIN_TOL_CM     8.0f   /* max distance to project onto a bypass */
#define BYPASS_SPOT_TOL_CM     10.0f  /* hit point to spot centre; cube half-diag is 7.1 cm */
#define TOF_FRONT_LEFT         1U     /* +-10 deg fronts, robot_config.h mount table */
#define TOF_FRONT_RIGHT        2U
#define BOOT_BKP_MAGIC         0x4D4D3032U  /* "MM02": validates RTC->BKP0R mode across NRST */
/* One streak per front sensor: the other front cone often sees a published
 * cube at the same time, and a shared counter was reset by it every sample. */
static uint8_t s_bypass_streak[TOF_COUNT];
static float s_det_spot_x[TOF_COUNT], s_det_spot_y[TOF_COUNT];
static uint8_t s_bypass_k;
static bool s_bypass_done;
static bool s_early_replan;
static bool s_auto_run_armed;        /* PWR-ON auto-start (SW3/SW4 broken); NRST toggles to BENCH/HUB */
static uint32_t s_auto_ready_ms;

/* Run 1 */
static uint8_t s_manual_gear = 5;    /* 1..9, speed = MAN_V * gear / 5 */
static uint32_t s_manual_t0_ms, s_manual_cmd_ms;
static bool s_manual_moving;

static const char *s_reset_cause = "?";
static uint8_t s_boot_reports = 3U;
static uint32_t s_boot_report_ms;

/* Bench motor test ($TEST,MOTOR): raw PWM with a 1500 ms dead-man. */
static bool s_test_mot_on;
static uint32_t s_test_mot_t0_ms;
static int32_t s_enc_last_l, s_enc_last_r;   /* totals at the previous $TEST,ENC */

/* Link */
static uint32_t s_tlm_period_ms = LINK_TLM_DEFAULT_HZ ? 1000U / LINK_TLM_DEFAULT_HZ : 0U;
static uint32_t s_tlm_ms;
static float s_tlm_s_cm, s_tlm_xte_cm;     /* last tracker output, 0 outside a run */
static uint32_t s_win_ms, s_win_busy_us, s_win_tof;
static uint8_t s_binlink_speed_pct = 100U; /* remote limit applied to hub DRIVE frames */

static uint32_t s_last_ms, s_last_step_ms, s_slow_ms;

/* Taught path */
#define REC_START_REPEAT_MS 1000U
#define REC_DUMP_PERIOD_MS  50U     /* 25 B lines: 500 B/s, with the 200 B/s telemetry under the 960 B/s of 9600 baud */
static uint32_t s_rec_start_ms, s_dump_ms, s_dump_i;
static bool s_dump_on;
static bool s_rec_saved;            /* the recording is built and in flash: a repeated $REC,STOP is a no-op */
static float s_xte_max_cm;          /* worst cross-track of this run, for the FINISH line */
static float s_tof_fix_cm;          /* total ToF shift of this run */
static uint16_t s_tof_fix_n;
static float s_fwd_fix_cm;          /* total along-track shift from the front sensors */
static uint16_t s_fwd_fix_n;
static uint32_t s_start_sum[4];     /* ToF averaged over the start countdown, path_rec order */
static uint16_t s_start_cnt[4];
static bool s_run_taught;           /* this run follows the taught path, or a detour off it */
static float s_block_hx, s_block_hy; /* what the fronts last saw on the path ahead */
static float s_block_cx, s_block_cy; /* estimated 10x10 cube centre behind (hx, hy) */
static bool s_block_valid;
static bool s_detour_is_astar;       /* true while s_replan holds a 2D arena A* finish route */
static float s_detour_rejoin_cm;
static uint8_t s_detour_n;
static bool s_early_detour, s_early_off; /* a new object seen in time / an early detour already failed */
#define PARAM_STORE_MAGIC   0x50415231U
#define REC_STORE_MAGIC     0x54415549U   /* changes with path_rec_image_t: an old image must not load */
#define TOF_FIX_MAX_HEADING 0.26f   /* rad; further off the path the rays land elsewhere */
#define TOF_FIX_MIN_CMS     3.0f
#define TAUGHT_AHEAD_CM     40.0f

static int mm(float cm) { return (int)lroundf(cm * 10.0f); }
static int cdeg(float rad) { return (int)lroundf(rad * 5729.578f); }

static uint32_t s_vbat_sag_ms;       /* time spent under VBAT_RUN_CUTOFF_V in this state */

static bool battery_low(void)
{
    return sensor_hub_pack_present() && sensor_hub_vbat() < VBAT_PREFLIGHT_MIN_V;
}

static void set_state(state_t st)
{
    s_state = st;
    s_state_ms = 0;
    s_vbat_sag_ms = 0;
    if (st != ST_RECOVERY) {         /* RECOVERY sheds these loads, every way out restores them */
        drv8833_enable(true);
        bsp_line_led_enable(true);
    }
}

/* Arena frame = START frame + the published origin (cm). */
static void arena_origin_cm(float *ox_cm, float *oy_cm)
{
    *ox_cm = 0.1f * (float)g_path_origin_arena.x_mm;
    *oy_cm = 0.1f * (float)g_path_origin_arena.y_mm;
}

/* A taught path replaces the map: the published cubes mean nothing on this
 * floor, so the wall nudge, the bypass and the A* replan are all off. */
static bool run_is_taught(void) { return s_run_taught; }

/* The path was driven clear, so whatever stands beside it may stay there. Only
 * a return on the stretch still ahead, inside the corridor the car sweeps, is
 * in the way. The diagonals look at what the car is passing: in a bend their
 * rays land on the path ahead even when the object is beside the car. The
 * fronts swing onto a real obstacle soon enough, and TOF_HALT_MM still covers
 * a diagonal that gets really close. */
static bool taught_blocked(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    float hx, hy, d;

    if (sensor != TOF_FRONT_LEFT && sensor != TOF_FRONT_RIGHT) {
        return false;
    }
    /* What the taught run saw here too was driven past: it is no obstacle. */
    if (s_pp.path == path_rec_path() &&
        !path_rec_front_unexpected(sensor == TOF_FRONT_LEFT ? PATH_REC_TOF_FRONT_L : PATH_REC_TOF_FRONT_R, s_pp.s, range_mm)) {
        return false;
    }
    tof_ray_hit(pose, sensor, range_mm, &hx, &hy);
    (void)path_project(s_pp.path, hx, hy, s_pp.s, s_pp.s + TAUGHT_AHEAD_CM, &d);
    if (d > params()->corridor_cm) {
        return false;
    }
    s_block_hx = hx;
    s_block_hy = hy;
    tof_ray_cube_center(pose, sensor, range_mm, &s_block_cx, &s_block_cy);
    s_block_valid = true;
    return true;
}

/* The floor, not the map, says where the car is: agree with what the diagonal
 * sensors read at this spot when the path was driven. */
static void taught_tof_fix(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    bool front = sensor == TOF_FRONT_LEFT || sensor == TOF_FRONT_RIGHT;

    if ((!front && sensor != TOF_DIAG_LEFT && sensor != TOF_DIAG_RIGHT) || s_v_cmd < TOF_FIX_MIN_CMS ||
        safety_guard_active() || s_pp.path != path_rec_path()) {
        return;                      /* the readings belong to the taught path, not to a detour */
    }
    float err = pose->th - path_heading_at(s_pp.path, s_pp.s);

    err = atan2f(sinf(err), cosf(err));
    if (fabsf(err) > TOF_FIX_MAX_HEADING) {
        return;
    }
    if (front) {                     /* along the path: the short end of replay 08/11 */
        float fwd = path_rec_front_fix(sensor == TOF_FRONT_LEFT ? PATH_REC_TOF_FRONT_L : PATH_REC_TOF_FRONT_R,
                                       s_pp.s, range_mm);

        if (fwd != 0.0f && fabsf(s_fwd_fix_cm + fwd) <= params()->fix_max_cm) {
            s_fwd_fix_cm += fwd;
            s_fwd_fix_n++;
            odom_shift_fwd(fwd);
        }
        return;
    }
    float step = path_rec_tof_fix(sensor == TOF_DIAG_LEFT ? 0U : 1U, s_pp.s, range_mm);

    if (step != 0.0f && fabsf(s_tof_fix_cm + step) <= params()->fix_max_cm) {
        s_tof_fix_cm += step;
        s_tof_fix_n++;
        odom_shift_lat(step);
    }
}

/* Something new on the path, seen while there is still room to steer around it
 * without stopping: from 25 cm the car turns gently, from the guard's 11 cm it
 * has to swing nearly square to the lane. Only what the taught run did not see:
 * at this range the ray is uncertain by 5 cm, and a known object beside the path
 * would look like it stands on it. */
static void clamp_right_wing_cube(float *cx_a, float *cy_a)
{
    if (*cx_a >= DET_WING_MIN_X_CM) {
        if (*cx_a < 125.0f) {
            *cx_a = 125.0f;
        } else if (*cx_a > 175.0f) {
            *cx_a = 175.0f;
        }
        if (*cy_a < 5.0f) {
            *cy_a = 5.0f;
        } else if (*cy_a > 115.0f) {
            *cy_a = 115.0f;
        }
    }
}

static void taught_early_detect(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    float ox, oy;

    arena_origin_cm(&ox, &oy);
    /* Competition rules guarantee zero random obstacles in O1-O3: gate strictly to right wing. */
    if (s_early_off || pose->x + ox < DET_APPROACH_MIN_X_CM || (float)s_detour_n >= params()->detour_max ||
        s_pp.path != path_rec_path() || (sensor != TOF_FRONT_LEFT && sensor != TOF_FRONT_RIGHT)) {
        return;
    }
    if ((float)range_mm < params()->early_min_mm || (float)range_mm > params()->early_max_mm ||
        !taught_blocked(pose, sensor, range_mm) ||
        s_block_hx + ox < DET_WING_MIN_X_CM || s_block_hy + oy < 0.0f) {
        s_bypass_streak[sensor] = 0U;
        return;
    }
    /* Stationary hit-spot filter (justmangoou pattern): real cubes stay put as the car closes in;
     * open-floor ToF glitches jump around and reset the streak to 1. */
    if (s_bypass_streak[sensor] == 0U ||
        hypotf(s_block_hx - s_det_spot_x[sensor], s_block_hy - s_det_spot_y[sensor]) > DET_SPOT_TOL_CM) {
        s_bypass_streak[sensor] = 1U;
        s_det_spot_x[sensor] = s_block_hx;
        s_det_spot_y[sensor] = s_block_hy;
        return;
    }
    if (++s_bypass_streak[sensor] >= BYPASS_CONFIRM_SAMPLES) {
        s_bypass_streak[sensor] = 0U;
        s_early_detour = true;
    }
}

/* Plan a collision-free 2D A* path from the car's current pose to ANY open chute on the O5
 * finish line (x in [126.5, 173.5] cm), avoiding all 17 static cubes + marked random cube(s).
 * Shared by both Option 1 (taught O4/O5) and Option 2 (golden path replan). Main loop only. */
static bool nav_plan_to_finish_astar(const pose_t *pose, bool park_wheels, const char *tag)
{
    float ox, oy;
    nav_waypoints_t wp;
    path_pt_t line[NAV_MAX_WP];

    arena_origin_cm(&ox, &oy);
    if (!nav_grid_plan_finish_cm(pose->x + ox, pose->y + oy, -12.0f, &wp)) {
        hm10_printf("# %s: no A* route (%uB planner RAM)\n", tag, nav_grid_ram_bytes());
        return false;
    }
    for (uint8_t i = 0; i < wp.n; i++) {
        line[i].x_mm = (int16_t)lroundf((wp.x_cm[i] - ox) * 10.0f);
        line[i].y_mm = (int16_t)lroundf((wp.y_cm[i] - oy) * 10.0f);
    }
    if (!path_smooth_build(&s_replan, line, wp.n, 20U, 6.0f, NULL, 0)) {
        hm10_printf("# %s: smoothing failed\n", tag);
        return false;
    }
    if (park_wheels) {
        uint32_t pm = bsp_irq_save();
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_VELOCITY);
        bsp_irq_restore(pm);
        safety_guard_reset();
        s_v_cmd = 0.0f;
    }
    s_pp.path = &s_replan.path;
    s_pp.s = 0.0f;
    s_detour_is_astar = true;
    hm10_printf("# %s: %u wp, %d cm to finish (exit x=%d cm)\n", tag, (unsigned)wp.n,
                (int)path_length_cm(&s_replan.path), (int)lroundf(wp.x_cm[wp.n - 1]));
    return true;
}

/* Blocked on a taught run: in the competition right wing (O4/O5), plan a full 2D A* route
 * around the estimated random cube and all 17 static cubes to the open O5 finish line
 * (capable of U-turning above #14/#15). On off-arena bench paths, fall back to local detour. */
static bool taught_detour(bool rolling)
{
    pose_t pose;
    path_pt_t line[PATH_REC_DETOUR_WP];
    const path_t *taught = path_rec_path();
    const uint16_t *rng = sensor_hub_tof_ranges();
    float ox, oy, rejoin = 0.0f;
    bool built = false;
    int side = 1;

    float det_cap = rolling ? (params()->detour_max > 0.0f ? params()->detour_max : 1.0f)
                            : (float)NAV_MAX_REPLANS;
    if ((float)s_detour_n >= det_cap || taught == NULL) {
        return false;
    }
    odom_get(&pose);
    arena_origin_cm(&ox, &oy);
    float len = path_length_cm(taught);

    /* Competition right wing (O4 / O5): unified 2D A* around 17 static cubes + random cube. */
    if (pose.x + ox >= DET_APPROACH_MIN_X_CM || (s_block_valid && s_block_cx + ox >= DET_WING_MIN_X_CM)) {
        if (s_block_valid) {
            float cx_a = s_block_cx + ox;
            float cy_a = s_block_cy + oy;
            clamp_right_wing_cube(&cx_a, &cy_a);
            nav_grid_mark_random_cm(cx_a, cy_a);
        }
        bool close_obs = s_block_valid && hypotf(s_block_hx - pose.x, s_block_hy - pose.y) < DET_CLOSE_PARK_CM;
        if (nav_plan_to_finish_astar(&pose, !rolling || close_obs, "ASTAR DETOUR")) {
            s_detour_rejoin_cm = len;
            s_block_valid = false;
            s_detour_n++;
            return true;
        }
        return false;
    }

    /* Non-arena bench floor fallback (local taught detour). */
    if (!s_block_valid) {
        return false;
    }
    float s = s_pp.path == taught ? s_pp.s : path_project(taught, pose.x, pose.y, 0.0f, len, NULL);
    side = path_rec_detour_side(s, rng[TOF_DIAG_LEFT], rng[TOF_DIAG_RIGHT]);
    if (side == 0) {
        hm10_printf("# DETOUR: no room, left %u right %u mm\n", rng[TOF_DIAG_LEFT], rng[TOF_DIAG_RIGHT]);
        return false;
    }
    built = path_rec_detour_line(pose.x, pose.y, pose.th, s_block_hx, s_block_hy, side, line, &rejoin) &&
            path_smooth_build(&s_replan, line, PATH_REC_DETOUR_WP, 20U, 8.0f, NULL, 0);
    if (!built) {
        hm10_printf("# DETOUR: no route back to the path inside the fence\n");
        return false;
    }
    if (!rolling) {
        uint32_t pm = bsp_irq_save();
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_VELOCITY);
        bsp_irq_restore(pm);
        safety_guard_reset();
        s_v_cmd = 0.0f;
    }
    s_pp.path = &s_replan.path;
    s_pp.s = 0.0f;
    s_detour_is_astar = false;
    s_detour_rejoin_cm = rejoin;
    s_block_valid = false;
    s_detour_n++;
    hm10_printf("# DETOUR %u %s%s at %d cm, joins at %d cm, left %u right %u mm\n", (unsigned)s_detour_n,
                side > 0 ? "left" : "right", rolling ? " rolling" : "", (int)s, (int)rejoin, rng[TOF_DIAG_LEFT], rng[TOF_DIAG_RIGHT]);
    return true;
}

/* Rasterize the 17 published static cubes into the A* grid. */
static void nav_grid_build_static(void)
{
    float ox, oy;

    arena_origin_cm(&ox, &oy);
    nav_grid_reset();
    for (uint8_t i = 0; i < g_static_cube_count; i++) {
        nav_grid_block_cube_cm(0.1f * (float)g_static_cubes[i].x_mm + ox,
                               0.1f * (float)g_static_cubes[i].y_mm + oy);
    }
}

/* On-chip dynamic replan (Option 2 golden path): the guard gave up, so plan
 * around everything the ToF array has marked to the open O5 finish line. Main loop only. */
static bool nav_try_replan(void)
{
    pose_t pose;

    if (s_replan_count >= NAV_MAX_REPLANS || run_is_taught()) {
        return false;
    }
    odom_get(&pose);
    if (!nav_plan_to_finish_astar(&pose, true, "REPLAN")) {
        return false;
    }
    s_replan_count++;
    return true;
}

/* True when this return is the drawn cube the active bypass routes around:
 * its hit point lands on the candidate spot (the spot is the cube centre, so
 * any surface return is within half a diagonal, 7.1 cm). While engaged, the
 * expected cube must not latch the guard's unknown-close flag - that would
 * halt the car exactly where the bypass is doing its job. */
static bool bypass_explains(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    float hx, hy, dx, dy;

    if (!s_bypass_done) {
        return false;
    }
    tof_ray_hit(pose, sensor, range_mm, &hx, &hy);
    dx = 0.1f * (float)g_candidate_spots[s_bypass_k].x_mm - hx;
    dy = 0.1f * (float)g_candidate_spots[s_bypass_k].y_mm - hy;
    return dx * dx + dy * dy <= BYPASS_SPOT_TOL_CM * BYPASS_SPOT_TOL_CM;
}

/* Feed one forward ToF sample on a golden-path run: on BYPASS_CONFIRM_SAMPLES
 * consecutive stationary unexplained hits in BYPASS_MIN_MM..BYPASS_MAX_MM inside
 * the right wing (O4/O5), either swap immediately onto a pre-computed bypass
 * g_bypass_paths[k] OR mark the cube centre and trigger a rolling 2D A* replan
 * (zero stop / zero reverse whenever the obstacle is >= 18 cm away). */
static void bypass_detect(uint8_t sensor, uint16_t range_mm, const pose_t *pose)
{
    float hx, hy, ox, oy;

    if (run_is_taught() || (sensor != TOF_FRONT_LEFT && sensor != TOF_FRONT_RIGHT)) {
        return;
    }
    arena_origin_cm(&ox, &oy);
    if (pose->x + ox < DET_APPROACH_MIN_X_CM ||
        range_mm < BYPASS_MIN_MM || range_mm > BYPASS_MAX_MM ||
        tof_ray_hits_static(pose, sensor, range_mm) ||
        bypass_explains(pose, sensor, range_mm)) {
        s_bypass_streak[sensor] = 0U;
        return;
    }
    tof_ray_hit(pose, sensor, range_mm, &hx, &hy);
    if (hx + ox < DET_WING_MIN_X_CM || hy + oy < 0.0f ||
        nav_grid_explains_random_cm(hx + ox, hy + oy)) {
        s_bypass_streak[sensor] = 0U;
        return;
    }
    /* Stationary hit-spot filter: real cubes stay put as the car closes in. */
    if (s_bypass_streak[sensor] == 0U ||
        hypotf(hx - s_det_spot_x[sensor], hy - s_det_spot_y[sensor]) > DET_SPOT_TOL_CM) {
        s_bypass_streak[sensor] = 1U;
        s_det_spot_x[sensor] = hx;
        s_det_spot_y[sensor] = hy;
        return;
    }
    if (++s_bypass_streak[sensor] < BYPASS_CONFIRM_SAMPLES) {
        return;
    }
    s_bypass_streak[sensor] = 0U;

    /* Fast path: if still on g_golden_path and hit matches a pre-computed bypass spot, swap at 0 ms. */
    if (!s_bypass_done && s_pp.path == &g_golden_path) {
        for (uint8_t k = 0; k < g_bypass_count; k++) {
            float dx = 0.1f * (float)g_candidate_spots[k].x_mm - hx;
            float dy = 0.1f * (float)g_candidate_spots[k].y_mm - hy;
            if (dx * dx + dy * dy > BYPASS_SPOT_TOL_CM * BYPASS_SPOT_TOL_CM) {
                continue;
            }
            float dist_cm;
            float s = path_project(&g_bypass_paths[k], pose->x, pose->y, 0.0f,
                                   path_length_cm(&g_bypass_paths[k]), &dist_cm);
            if (dist_cm > BYPASS_JOIN_TOL_CM) {
                return;    /* not near the branch yet: re-confirm on later samples */
            }
            s_pp.path = &g_bypass_paths[k];
            s_pp.s = s;
            s_bypass_k = k;
            s_bypass_done = true;
            hm10_printf("# BYPASS %u: join %d cm off golden, %d cm to go\n",
                        (unsigned)k, (int)lroundf(dist_cm),
                        (int)(path_length_cm(&g_bypass_paths[k]) - s));
            return;
        }
    }

    /* General path: ANY random cube anywhere in O4/O5 -> mark estimated cube centre and
     * trigger an on-the-fly rolling 2D A* replan (no stop, no reverse). */
    float cx, cy, cx_a, cy_a;
    tof_ray_cube_center(pose, sensor, range_mm, &cx, &cy);
    cx_a = cx + ox;
    cy_a = cy + oy;
    clamp_right_wing_cube(&cx_a, &cy_a);
    nav_grid_mark_random_cm(cx_a, cy_a);
    s_block_hx = hx;
    s_block_hy = hy;
    s_block_cx = cx;
    s_block_cy = cy;
    s_block_valid = true;
    s_early_replan = true;
}

/* ------------------------------------------------------------------------ */
static void rec_finish(void);
static void enter_armed(void);

/* Leaving MANUAL while teaching saves the path (pad Y, SW3, hub ARM): before
 * this only BACK / $REC,STOP did, and Y threw the whole lap 1 away. */
static void leave_manual(void)
{
    if (s_state == ST_MANUAL && path_rec_active()) {
        rec_finish();                /* ends in ARMED through rec_park_wheels() */
    } else {
        enter_armed();
    }
}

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
    hm10_printf("# ARMED: SW3 hold 0.5 s = run, SW3 tap = %s\n", LINK_BENCH_MODE ? "MANUAL" : "part line");
}

static void enter_manual(void)
{
    const pose_t pose = { 0.0f, 0.0f, START_HEADING_RAD };   /* origin = where the car stands now */

    path_rec_stop();             /* a recording never spans two odometry origins */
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
    hm10_printf("# MANUAL: SW3 tap = ARMED, W/A/S/D drive, Space stop, 1-9 speed\n");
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
    hm10_printf("# CALIBRATE: release the buttons, stand still (gyro), then slide over white and black (line)\n");
}

/* Rule 5 leaves the lateral position to the team, but the car resumes from the
 * golden path, so the operator has to be told where that is. */
static void print_part_line(uint8_t k)
{
    float x, y, ox, oy;

    path_point_at(&g_golden_path, 0.1f * (float)g_golden_path.ckpt_s_mm[k], &x, &y);
    arena_origin_cm(&ox, &oy);
    hm10_printf("# part line %u: axle at arena (%d, %d) cm, nose along the lane\n", (unsigned)k,
                (int)lroundf(x + ox), (int)lroundf(y + oy));
}

/* Start (or resume) a run. Refused while the hub streams BRAKE: its E-STOP
 * is latched and the very next frame would abort the run anyway. */
static bool begin_run(bool resume, uint8_t ckpt, const char *src)
{
    const path_t *path = path_rec_path() != NULL ? path_rec_path() : &g_golden_path;
    bool taught = path != &g_golden_path;
    bool was_detour = s_pp.path == &s_replan.path;

    if (binlink_estop_active(bsp_millis())) {
        hm10_printf("# RUN refused (%s): hub E-STOP latched, press A on the pad\n", src);
        return false;
    }
    /* The car stands still here, so this is the resting voltage of the pack. */
    if (battery_low()) {
        hm10_printf("# RUN REFUSED: battery low (%dmV < %dmV)\n", (int)lroundf(sensor_hub_vbat() * 1000.0f),
                    (int)lroundf(VBAT_PREFLIGHT_MIN_V * 1000.0f));
        ui_led_alarm(true);
        return false;
    }
    hm10_printf("# RUN request from %s\n", src);
    /* A taught path has no part lines: resume means "go on from where the car
     * stands", and only out of RECOVERY. */
    if (taught && s_state != ST_RECOVERY) {
        resume = false;
    }
    hm10_printf("# path: %s, %d cm%s\n", taught ? "TAUGHT" : "golden", (int)path_length_cm(path), resume ? ", resume" : "");
    s_resume = resume;
    s_run_taught = taught;
    safety_guard_set_diag_halt(taught ? (uint16_t)params()->diag_halt_mm : 0U);
    s_pp.path = path;
    memset(s_bypass_streak, 0, sizeof s_bypass_streak);
    s_bypass_done = false;          /* a resume gets its own chance to see the cube */
    if (!resume) {
        bool floor_ok = itr1502_calibration_commit();
        if (floor_ok) {
            (void)params_set("LINE_THR", (float)itr1502_threshold());
        }
        hm10_printf("# START: gyro bias %d mdps (%s), line thr %u (%s)\n",
                    (int)lroundf(mpu6050_bias_dps() * 1000.0f), sensor_hub_gyro_ready() ? "ok" : "NOT READY",
                    itr1502_threshold(), floor_ok ? "calibrated" : "DEFAULT - check polarity");
        hm10_printf("# origin (0,0) = here; arena = pose + (%d,%d) mm\n", g_path_origin_arena.x_mm,
                    g_path_origin_arena.y_mm);
        /* The path table is stored relative to its own first point, so the
         * run starts at (0, 0) wherever the team put the car down. */
        s_start_pose.x = s_start_pose.y = 0.0f;
        s_start_pose.th = START_HEADING_RAD;
        s_pp.s = 0.0f;
        s_replan_count = 0U;
        s_xte_max_cm = 0.0f;
        s_tof_fix_cm = 0.0f;
        s_tof_fix_n = 0U;
        s_fwd_fix_cm = 0.0f;
        s_fwd_fix_n = 0U;
        memset(s_start_sum, 0, sizeof s_start_sum);
        memset(s_start_cnt, 0, sizeof s_start_cnt);
        s_detour_n = 0U;
        s_block_valid = false;
        s_detour_is_astar = false;
        s_early_detour = s_early_off = false;
        s_early_replan = false;
    } else if (taught) {
        odom_get(&s_start_pose);     /* s_pp.s still says where it stopped */
        if (was_detour) {            /* unless it was counting along a detour */
            s_pp.s = path_project(path, s_start_pose.x, s_start_pose.y, 0.0f, path_length_cm(path), NULL);
            s_detour_is_astar = false;
        }
    } else {
        float s = 0.1f * (float)path->ckpt_s_mm[ckpt], ox, oy;

        path_point_at(path, s, &s_start_pose.x, &s_start_pose.y);
        arena_origin_cm(&ox, &oy);
        /* Rule 5: the nose points along the lane, up to 41 deg off the path here. */
        s_start_pose.th = path_lane_heading(s_start_pose.x + ox, s_start_pose.y + oy);
        s_pp.s = s;
        hm10_printf("# RESUME from part line %u\n", ckpt);
    }
    /* Fresh 2D A* static map for BOTH taught and golden runs; a resume keeps dynamic markings. */
    if (!resume || !s_grid_ready) {
        nav_grid_build_static();
        s_grid_ready = true;
    }
    s_release_ms = 0;
    ui_clear_events();
    ui_led_pattern(LED_PATTERN_COUNTDOWN);     /* not the 10 Hz error strobe of RECOVERY */
    set_state(ST_START_DELAY);
    return true;
}

static void enter_recovery(const char *why)
{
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
    bsp_line_led_enable(false);      /* load shedding; the driver sleeps in step_recovery */

    if (run_is_taught()) {
        s_wait_release = true;
        ui_led_pattern(LED_PATTERN_FAST_STROBE);
        set_state(ST_RECOVERY);
        hm10_printf("# RECOVERY (%s): taught path, %d cm along it, tof_fix=%dmm n=%u fwd_fix=%dmm n=%u. Clear the way, then SW3 hold or $RESUME goes on from here\n",
                    why, (int)s_pp.s, mm(s_tof_fix_cm), (unsigned)s_tof_fix_n, mm(s_fwd_fix_cm), (unsigned)s_fwd_fix_n);
        return;
    }
    /* Default to the last checkpoint already behind the robot. A replanned
     * path carries no checkpoints (path_smooth_build with n_ckpt = 0), so
     * fall back to the golden path's table - the operator puts the car back
     * on a published part line either way. */
    const path_t *ck = (s_pp.path == &s_replan.path) ? &g_golden_path : s_pp.path;
    float s_ck = s_pp.s;
    if (ck != s_pp.path) {
        /* s_pp.s counts from where the replan started, not along the golden path. */
        pose_t pose;

        odom_get(&pose);
        s_ck = path_project(ck, pose.x, pose.y, 0.0f, path_length_cm(ck), NULL);
    }
    s_ckpt = 0;
    for (uint8_t k = 0; k < g_path_num_checkpoints; k++) {
        if (0.1f * (float)ck->ckpt_s_mm[k] <= s_ck) {
            s_ckpt = k;
        }
    }
    s_wait_release = true;
    ui_led_pattern(LED_PATTERN_FAST_STROBE);   /* the error strobe */
    set_state(ST_RECOVERY);
    hm10_printf("# RECOVERY (%s): put the car just past part line %u, MODE tap = next line, MODE hold = resume\n", why, s_ckpt);
    print_part_line(s_ckpt);
}

/* In-run battery guard, every 10 ms step of RUN and MANUAL. A cornering sag
 * (100-200 ms) recovers before the debounce ends; a pack that stays low is
 * empty. nSLEEP goes low at once: no brake, but no current either. Returns
 * true when the car was stopped. */
static bool battery_cut(void)
{
    if (!sensor_hub_pack_present()) {
        return false;                /* USB bench, no pack seen since boot */
    }
    float v = sensor_hub_vbat();
    const char *why = NULL;

    if (sensor_hub_vbat_fast() < VBAT_BROWNOUT_CRITICAL_V) {
        why = "battery brownout";
    } else if (v >= VBAT_RUN_CUTOFF_V) {
        s_vbat_sag_ms = 0;
    } else if ((s_vbat_sag_ms += STEP_MS) >= VBAT_SAG_DEBOUNCE_MS) {
        why = "battery depleted";
    }
    if (why == NULL) {
        return false;
    }
    enter_recovery(why);
    drv8833_enable(false);
    return true;
}

/* ------------------------------------------------------------------------ */
static void step_armed(void)
{
    itr1502_calibration_feed();

    /* SW3/PB5 held for 0.5 s: START AUTONOMOUS RUN! (Standalone 1-button lifesaver) */
    if (ui_long_press(BTN_MODE)) {
        /* After an MCU reset (rule 5) the part line picked by taps must count:
         * SW4 is dead, so this hold is the only start there is. */
        (void)begin_run(s_ckpt_sel != 0U, s_ckpt_sel, "SW3");
        return;
    }
    /* Echo the press itself: the operator sees on the hub that SW3 reaches
     * the firmware before the 0.5 s hold completes. */
    if (ui_press_edge(BTN_MODE)) {
        hm10_printf("# SW3 down: hold 0.5 s = run\n");
    }
#if LINK_BENCH_MODE
    /* Bench only: SW3/PB5 click opens MANUAL mode. Discard clicks during state transition window (< 300ms) */
    if (s_state_ms < 300U) {
        (void)ui_click(BTN_START);
        (void)ui_click(BTN_MODE);
    } else if (ui_click(BTN_START) || ui_click(BTN_MODE)) {
        enter_manual();
        return;
    }
#else
    /* MODE tapped: pick the part line the next run starts from. Reachable in competition mode only. */
    if (ui_click(BTN_MODE)) {
        s_ckpt_sel = (uint8_t)((s_ckpt_sel + 1U) % g_path_num_checkpoints);
        ui_led_count_once((uint8_t)(s_ckpt_sel + 1U));
        print_part_line(s_ckpt_sel);
        return;
    }
#endif
    if (ui_click(BTN_START)) {
        (void)begin_run(s_ckpt_sel != 0U, s_ckpt_sel, "SW4");
        return;
    }

    /* PWR-ON auto-start (SW3 & SW4 broken on PCB): launches automatically once
     * battery pack is present, gyro bias is settled, and no Hub BLE link is active.
     * Tap Black Pill NRST once to toggle into BENCH/HUB (stays still in ARMED). */
    if (s_auto_run_armed) {
        if (!sensor_hub_pack_present() || battery_low() ||
            binlink_active(bsp_millis()) || binlink_estop_active(bsp_millis())) {
            s_auto_run_armed = false;
            s_auto_ready_ms = 0U;
        } else if (sensor_hub_gyro_ready() || s_state_ms >= 3000U) {
            ui_led_blink(150U, 150U);
            s_auto_ready_ms += STEP_MS;
            if (s_auto_ready_ms >= AUTO_START_WAIT_MS) {
                s_auto_run_armed = false;
                s_auto_ready_ms = 0U;
                (void)begin_run(false, 0U, "PWR-AUTO");
                return;
            }
            return;
        }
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
                hm10_printf("# gyro bias %d mdps (%u samples, %s)\n",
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
            if (ok) {
                (void)params_set("LINE_THR", (float)itr1502_threshold());
            }

            hm10_printf("# line threshold %u (%s)\n", itr1502_threshold(),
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

/* Taught run, standing on the start: compare the countdown average with what
 * the sensors read where teaching began and start the odometry where the car
 * really is. Without it the diagonal fix only wakes after FIX_SPAN points, and
 * replay 2 stopped on a 2-3 cm placement error. */
#define START_CHECK_MAX_MM  1000U
#define START_CHECK_MIN_N   10U
static void taught_start_offset(void)
{
    uint16_t live[4];
    float lat, fwd, cap = params()->fix_max_cm;

    for (unsigned k = 0U; k < 4U; k++) {
        live[k] = s_start_cnt[k] >= START_CHECK_MIN_N ? (uint16_t)(s_start_sum[k] / s_start_cnt[k]) : 0xFFFFU;
    }
    uint8_t got = path_rec_start_offset(live, &lat, &fwd);
    bool use_lat = (got & PATH_REC_START_LAT) != 0U && fabsf(lat) <= cap;
    bool use_fwd = (got & PATH_REC_START_FWD) != 0U && fabsf(fwd) <= cap;

    hm10_printf("# START check: lat %dmm %s, fwd %dmm %s (L %u R %u FL %u FR %u mm)\n", mm(lat),
                use_lat ? "used" : (got & PATH_REC_START_LAT) ? "TOO BIG, re-place the car" : "n/a", mm(fwd),
                use_fwd ? "used" : (got & PATH_REC_START_FWD) ? "TOO BIG, re-place the car" : "n/a",
                live[0], live[1], live[2], live[3]);
    lat = use_lat ? lat : 0.0f;
    fwd = use_fwd ? fwd : 0.0f;
    s_tof_fix_cm = lat;              /* counts against the same FIX_MAX budget as the run */
    s_fwd_fix_cm = fwd;
    float c = cosf(s_start_pose.th), s = sinf(s_start_pose.th);
    s_start_pose.x += fwd * c - lat * s;
    s_start_pose.y += fwd * s + lat * c;
}

static void step_start_delay(void)
{
    /* Wait for the finger to leave the button, then a 1.5 s settle time. */
    if (ui_is_down(BTN_START) || ui_is_down(BTN_MODE)) {
        s_release_ms = 0U;
        ui_clear_events();
    } else {
        s_release_ms += STEP_MS;
        if (s_release_ms > 100U && (ui_press_edge(BTN_START) || ui_press_edge(BTN_MODE))) {
            enter_armed();          /* Button tap cancels the start */
            return;
        }
    }
    if (s_release_ms < START_DELAY_MS) {
        ui_led_pattern(LED_PATTERN_COUNTDOWN);
        if (s_run_taught && !s_resume && s_release_ms >= START_DELAY_MS / 2U) {
            /* Hands off and still: average what the car sees, the way micromouse-hust
             * waits for steady wall readings before it trusts them. */
            const uint16_t *rng = sensor_hub_tof_ranges();
            const uint8_t map[4] = { TOF_DIAG_LEFT, TOF_DIAG_RIGHT, TOF_FRONT_LEFT, TOF_FRONT_RIGHT };

            for (unsigned k = 0U; k < 4U; k++) {
                if (rng[map[k]] <= START_CHECK_MAX_MM) {   /* not 8190 / 0xFFFF out of range */
                    s_start_sum[k] += rng[map[k]];
                    s_start_cnt[k]++;
                }
            }
        }
        return;
    }
    if (s_run_taught && !s_resume) {
        taught_start_offset();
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
    /* The first tick of a run has no valid stamp: this one is from the last run. */
    if (s_state_ms > STEP_MS && s_last_tracker_ms != 0 && bsp_millis() - s_last_tracker_ms > 200U) {
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_BRAKE);
        enter_recovery("tracker stalled");
        s_last_tracker_ms = 0;
        return;
    }
    s_last_tracker_ms = bsp_millis();

    if (battery_cut()) {
        return;
    }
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
    if (safety_guard_tof_gave_up()) {
        /* Blocked after all retries: try to route around it on-chip before
         * giving the run up to the operator. */
        if (run_is_taught() ? !taught_detour(false) : !nav_try_replan()) {
            enter_recovery("blocked");
            return;
        }
    }
    if (s_early_detour) {
        s_early_detour = false;
        if (run_is_taught() && s_pp.path == path_rec_path() && !safety_guard_active() && !taught_detour(true)) {
            s_early_off = true;      /* the guard still stops the car if it gets close */
        }
    }
    if (s_early_replan) {
        s_early_replan = false;
        if (!run_is_taught() && !safety_guard_active() && s_replan_count < NAV_MAX_REPLANS) {
            pose_t rpose;
            odom_get(&rpose);
            float d_obs = s_block_valid ? hypotf(s_block_hx - rpose.x, s_block_hy - rpose.y) : 99.0f;
            bool park = d_obs < DET_CLOSE_PARK_CM;
            if (nav_plan_to_finish_astar(&rpose, park, "ROLLING_A*")) {
                s_replan_count++;
            }
        }
    }
    if (safety_guard_line_gave_up()) {
        enter_recovery("blocked");
        return;
    }

    odom_get(&pose);

    if (!run_is_taught()) {
        /* Wall re-localization: when both diagonal ToF beams see the side walls
         * of the corridor, nudge the odometry pose toward the centre. The nudge
         * must persist, so it goes back into the odometry state. */
        tof_ray_t ray;
        float w_l = 0.0f, w_r = 0.0f;
        control_task_get_wheel_speeds(&w_l, &w_r);
        ray.omega_rads = (w_r - w_l) / WHEEL_TRACK_CM;
        const uint16_t *rng = sensor_hub_tof_ranges();
        ray.d_left_mm = rng[TOF_DIAG_LEFT];
        ray.d_right_mm = rng[TOF_DIAG_RIGHT];
        /* a return the static map explains is a cube, not a corridor wall */
        if (tof_ray_hits_static(&pose, TOF_DIAG_LEFT, ray.d_left_mm)) {
            ray.d_left_mm = VL53L0X_OUT_OF_RANGE;
        }
        if (tof_ray_hits_static(&pose, TOF_DIAG_RIGHT, ray.d_right_mm)) {
            ray.d_right_mm = VL53L0X_OUT_OF_RANGE;
        }
        pose_t pose_before = pose;
        if (tof_wall_realign_step(&ray, &pose, STEP_DT)) {
            odom_shift_lat(-(pose.x - pose_before.x) * sinf(pose.th) +
                           (pose.y - pose_before.y) * cosf(pose.th));
        }
    }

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
    if (out.cross_track > s_xte_max_cm) {
        s_xte_max_cm = out.cross_track;
    }
    if (run_is_taught()) {
        const path_t *tp = path_rec_path();
        if (s_pp.path == &s_replan.path && s_detour_is_astar) {
            /* On a 2D A* detour to the O5 finish line: enforce the real U-arena boundary
             * instead of a fixed +/-18 cm corridor around the taught path (allows U-turns). */
            float f_ox, f_oy;
            arena_origin_cm(&f_ox, &f_oy);
            if (!nav_grid_in_arena_cm(pose.x + f_ox, pose.y + f_oy, 2.5f)) {
                enter_recovery("fence");
                return;
            }
        } else {
            /* The fence in place of the tape: the car can not see tape, but it does
             * know how far it has strayed from where it was driven. */
            float off = out.cross_track;
            float fence = params()->fence_run_cm;

            if (s_pp.path != tp) {
                (void)path_project(tp, pose.x, pose.y, 0.0f, path_length_cm(tp), &off);
            }
            if (off > fence) {
                enter_recovery("fence");
                return;
            }
        }
    }

    if (out.done && run_is_taught() && s_pp.path != path_rec_path()) {
        s_pp.path = path_rec_path();
        s_pp.s = s_detour_rejoin_cm;
        s_detour_is_astar = false;
        hm10_printf("# DETOUR done, back on the taught path at %d cm\n", (int)s_pp.s);
        if (s_pp.s >= path_length_cm(path_rec_path()) - 2.0f) {
            out.done = true; /* Ô 5 detour punches directly across the finish line */
        } else {
            return;
        }
    }
    if (out.done) {
        uint32_t t = bsp_millis() - s_run_t0_ms;
        control_task_set_mode(CONTROL_BRAKE);
        safety_guard_arm(false, false);
        ui_led_pattern(LED_PATTERN_SOLID);
        set_state(ST_FINISHED);
        hm10_printf("# FINISH t=%lu.%lus line_events=%u tof_events=%u xte_max=%dmm end=%d,%dmm tof_fix=%dmm n=%u fwd_fix=%dmm n=%u\n", UL(t / 1000U),
                    UL(t % 1000U / 100U), safety_guard_line_events(), safety_guard_tof_events(),
                    mm(s_xte_max_cm), mm(pose.x), mm(pose.y), mm(s_tof_fix_cm), (unsigned)s_tof_fix_n, mm(s_fwd_fix_cm), (unsigned)s_fwd_fix_n);
        return;
    }

    /* The tape guard is off while the nose legitimately crosses the start and
     * finish lines; everywhere else (including O4/O5 detours!) SENS1 stays armed. */
#if LINE_GUARD_ENABLE
    float l_ox, l_oy;
    arena_origin_cm(&l_ox, &l_oy);
    bool on_detour = (s_pp.path == &s_replan.path);
    bool in_start_blank = (!on_detour && out.s <= LINE_GUARD_OFF_START_CM);
    bool in_finish_blank = on_detour
                           ? (pose.x + l_ox >= 120.0f && pose.y + l_oy <= 25.0f)
                           : (out.remaining <= LINE_GUARD_OFF_END_CM);
    bool line_arm = (params()->line_en >= 0.5f) && !in_start_blank && !in_finish_blank;
    safety_guard_arm(line_arm, run_is_taught() || out.remaining > 10.0f);
#else
    /* A taught path may end anywhere, even right in front of something: the first
     * detour run drove up to a kettle with the guard off for the last 10 cm. */
    safety_guard_arm(false, run_is_taught() || out.remaining > 10.0f);
#endif

    if (safety_guard_active()) {
        /* The guard owns the wheels; restart the ramp from rest afterwards. */
        s_v_cmd = 0.0f;
        control_task_set_twist(0.0f, 0.0f);
        return;
    }

    float v_target = vel_profile_limit(path, out.s, p->cruise_cms, p->decel_cms2, p->a_lat_cms2);
    /* High-speed O4/O5 scan cap: ease down to O4_SCAN_MAX_CMS while scanning an
     * unconfirmed right wing so upward ToF has ~35 cm to swap/replan smoothly. */
    float sc_ox, sc_oy;
    arena_origin_cm(&sc_ox, &sc_oy);
    if (v_target > O4_SCAN_MAX_CMS && pose.x + sc_ox >= DET_APPROACH_MIN_X_CM &&
        pose.y + sc_oy > 15.0f && !s_bypass_done && s_pp.path != &s_replan.path) {
        v_target = O4_SCAN_MAX_CMS;
    }
    s_v_cmd = vel_profile_ramp(s_v_cmd, v_target, p->accel_cms2, p->decel_cms2, STEP_DT);

    float v = s_v_cmd, w;
    float pivot_rad = (s_pp.path == &s_replan.path) ? REPLAN_PIVOT_RAD : PIVOT_HEADING_ERR_RAD;
    if (fabsf(out.heading_err) > pivot_rad) {
        /* Pointing well away from the path: smooth proportional pivot (1.5..4.0 rad/s)
         * avoids tire squeal & wheel slip on smooth tiles. */
        float w_mag = 4.0f * fabsf(out.heading_err);
        if (w_mag < PIVOT_OMEGA_MIN_RADS) {
            w_mag = PIVOT_OMEGA_MIN_RADS;
        } else if (w_mag > PIVOT_OMEGA_MAX_RADS) {
            w_mag = PIVOT_OMEGA_MAX_RADS;
        }
        v = s_v_cmd = 0.0f;
        w = out.heading_err > 0.0f ? w_mag : -w_mag;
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
    /* The brake has done its work after 1 s: sleep the driver (nSLEEP low). */
    if (s_state_ms == 1000U) {       /* once: the bench $TEST,MOTOR may wake it again */
        drv8833_enable(false);
    }
    if (s_wait_release) {
        if (!ui_is_down(BTN_START) && !ui_is_down(BTN_MODE)) {
            s_wait_release = false;
            ui_clear_events();
        }
        return;
    }
    if (ui_click(BTN_MODE) && !run_is_taught()) {
        s_ckpt = (uint8_t)((s_ckpt + 1U) % g_path_num_checkpoints);
        ui_led_count_once((uint8_t)(s_ckpt + 1U));   /* the error strobe resumes after */
        print_part_line(s_ckpt);
    }
    /* SW3 held: resume from the selected part line (SW4/START is dead). */
    if (ui_click(BTN_START) || ui_long_press(BTN_MODE)) {
        (void)begin_run(true, s_ckpt, "SW3");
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

    if (battery_cut()) {
        return;
    }
    if (path_rec_active()) {
        pose_t pose;

        const uint16_t *rng = sensor_hub_tof_ranges();

        odom_get(&pose);
        path_rec_set_tof(rng[TOF_DIAG_LEFT], rng[TOF_DIAG_RIGHT], rng[TOF_FRONT_LEFT], rng[TOF_FRONT_RIGHT]);
        path_rec_feed(pose.x, pose.y);
    }

    /* SW3/PB5 click or hold goes back to ARMED: a hold must not look dead, and
     * the run starts from ARMED because the gyro bias is learned there.
     * Discard clicks during transition window (< 300ms) */
    if (s_state_ms < 300U) {
        (void)ui_click(BTN_START);
        (void)ui_click(BTN_MODE);
    } else if (ui_click(BTN_START) || ui_click(BTN_MODE) || ui_long_press(BTN_MODE)) {
        leave_manual();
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
    case 'M': leave_manual(); return;             /* remote exit to ARMED */
    case 'X': {
        uint32_t t = bsp_millis() - s_manual_t0_ms;
        hm10_printf("# MAPPING DONE t=%lu.%lus\n", UL(t / 1000U), UL(t % 1000U / 100U));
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

    hm10_printf("# state=%d vbat=%dmV imu=%d gyro_ready=%d tof_mask=0x%X d=%u,%u,%u,%u line=%u,%u thr=%u i2c_err=%lu hse=%d "
                "tlm=%lu bench=%d nav=%uB\n",
                (int)s_state, (int)lroundf(sensor_hub_vbat() * 1000.0f), sensor_hub_imu_ok(), sensor_hub_gyro_ready(),
                sensor_hub_tof_present_mask(), d[0], d[1], d[2], d[3], itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT),
                itr1502_threshold(), UL(bsp_i2c_error_count()), bsp_clock_is_hse(),
                UL(s_tlm_period_ms ? 1000U / s_tlm_period_ms : 0U), LINK_BENCH_MODE,
                nav_grid_ram_bytes());
}

/* ToF samples arrive here from the main loop, one sensor at a time. */
static void on_tof_sample(uint8_t sensor, uint16_t range_mm)
{
    pose_t pose;

    if (s_state == ST_RUN) {
        /* The map is known, so a close return that no static cube explains
         * is the random cube (or the car is lost): let the guard stop for
         * it, and feed the same hit into the replan grid so A* routes
         * around it. An engaged bypass routes around that same cube, so its
         * returns are expected and must not latch the guard. */
        odom_get(&pose);
        bool taught = run_is_taught();
        bool on_astar = (s_pp.path == &s_replan.path && s_detour_is_astar);
        bool unknown = false;
        if (range_mm < TOF_UNKNOWN_HALT_MM) {
            if (taught && !on_astar) {
                unknown = taught_blocked(&pose, sensor, range_mm);
            } else {
                float hx, hy, ox, oy;
                tof_ray_hit(&pose, sensor, range_mm, &hx, &hy);
                arena_origin_cm(&ox, &oy);
                unknown = !tof_ray_hits_static(&pose, sensor, range_mm) &&
                          !bypass_explains(&pose, sensor, range_mm) &&
                          !nav_grid_explains_random_cm(hx + ox, hy + oy);
                if (unknown) {
                    float cx, cy, cx_a, cy_a;
                    tof_ray_cube_center(&pose, sensor, range_mm, &cx, &cy);
                    cx_a = cx + ox;
                    cy_a = cy + oy;
                    clamp_right_wing_cube(&cx_a, &cy_a);
                    nav_grid_mark_random_cm(cx_a, cy_a);
                    s_block_hx = hx;
                    s_block_hy = hy;
                    s_block_cx = cx;
                    s_block_cy = cy;
                    s_block_valid = true;
                }
            }
        }
        safety_guard_tof_unknown(sensor, unknown);
        if (taught && !on_astar) {
            taught_tof_fix(&pose, sensor, range_mm);
            taught_early_detect(&pose, sensor, range_mm);
        } else if (!taught && !safety_guard_active()) {
            /* 9-ray VL53L0X cone localization against the 17 static cubes (anti-drift odometry).
             * O1-O3 (x < 105 cm, pure static): 6 cm gate, 0.15 cm step + yaw correction.
             * O4-O5 (x >= 105 cm, random cube possible): tight 3 cm gate, 0.05 cm pos-only. */
            float ox_l, oy_l, dl = 0.0f, df = 0.0f, dth = 0.0f;
            arena_origin_cm(&ox_l, &oy_l);
            bool in_static = (pose.x + ox_l) < 105.0f;
            if (tof_localize_static(&pose, sensor, range_mm,
                                    in_static ? 6.0f : 3.0f,
                                    in_static ? 0.15f : 0.05f,
                                    &dl, &df, in_static ? &dth : NULL)) {
                if (dl != 0.0f) { odom_shift_lat(dl); }
                if (df != 0.0f) { odom_shift_fwd(df); }
                if (in_static && dth != 0.0f) { odom_add_gyro(dth); }
                odom_get(&pose);
            }
        }
        bypass_detect(sensor, range_mm, &pose);
    } else if (s_state == ST_MANUAL && range_mm <= 600U && s_tlm_period_ms != 0U && !binlink_active(bsp_millis())) {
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
    link_send("P,%s,%s,%u", params_name(i), v, (unsigned)i);   /* index: the hub's $SET,#i for long lines */
}

static int param_index(const char *name)
{
    /* "#12": the BLE module splits writes at 20 bytes and garbles the second
     * packet ("TX=" inserted), so the hub shortens long $SET lines to an index. */
    if (name[0] == '#' && name[1] >= '0' && name[1] <= '9') {
        int i = 0;
        const char *p = name + 1;

        for (; *p >= '0' && *p <= '9' && i < 100; p++) {
            i = 10 * i + (*p - '0');
        }
        return *p == '\0' && i < (int)params_count() ? i : -1;
    }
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
        if (link_streq(params_name((uint8_t)i), "LINE_THR")) {
            itr1502_set_threshold((uint16_t)lroundf(v));
        }
        send_param((uint8_t)i);
        link_send("ACK,SET");
    }
}

static void cmd_def(const link_cmd_t *c)
{
    (void)c;
    params_reset();
    itr1502_set_threshold((uint16_t)lroundf(params()->line_thr));
    link_send("ACK,DEF");
}

/* Keep the $SET values across a power loss, in their own flash sector: saving
 * must never put the taught path at risk. A write freezes the speed loop, so
 * only from ARMED, where the wheels are off. */
static void cmd_save(const link_cmd_t *c)
{
    static float v[32];
    uint32_t n = params_count();

    (void)c;
    if (s_state != ST_ARMED || n > sizeof v / sizeof v[0]) {
        link_send("NAK,SAVE,STATE");
        return;
    }
    if (battery_low()) {
        link_send("NAK,SAVE,VBAT");
        return;
    }
    params_export(v);
    const uint32_t *st = bsp_store_read(BSP_STORE_PARAMS);

    /* The hub repeats a text command: an unchanged set does not wear the flash. */
    if ((st[0] == PARAM_STORE_MAGIC && st[1] == n && memcmp(&st[3], v, n * sizeof(float)) == 0) ||
        bsp_store_write(BSP_STORE_PARAMS, PARAM_STORE_MAGIC, n, params_crc(v, n), v, n * (uint32_t)sizeof(float))) {
        link_send("ACK,SAVE,%lu", UL(n));
    } else {
        link_send("NAK,SAVE,FLASH");
    }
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

/* ---- $TEST hardware bring-up harness (ST_ARMED, or any idle state in bench
 * mode). Every sub-command is read-only except $TEST,MOTOR, which drives raw
 * open-loop PWM and is killed by the 1500 ms dead-man in motor_test_tick(). */
static void cmd_test(const link_cmd_t *c)
{
    if (s_state != ST_ARMED && !LINK_BENCH_MODE) {
        link_send("NAK,TEST,STATE");
        return;
    }
    if (c->argc >= 4U && link_streq(c->argv[1], "MOTOR")) {
        bool left = link_streq(c->argv[2], "L");
        float pct;

        if ((!left && !link_streq(c->argv[2], "R")) || !link_parse_float(c->argv[3], &pct) ||
            pct > 100.0f || pct < -100.0f) {
            link_send("NAK,TEST,MOTOR");
            return;
        }
        float duty = 0.01f * pct;
        if (left) {
            control_task_test_motor(duty, 0.0f);
        } else {
            control_task_test_motor(0.0f, duty);
        }
        drv8833_enable(true);        /* RECOVERY may have put the driver to sleep */
        s_test_mot_t0_ms = bsp_millis();
        s_test_mot_on = true;
        link_send("ACK,TEST,MOTOR,1500MS");
        return;
    }
    if (c->argc >= 2U && link_streq(c->argv[1], "ENC")) {
        int32_t tl = 0, tr = 0;

        control_task_get_enc_totals(&tl, &tr);
        link_send("ENC,%ld,%ld,%ld,%ld", (long)(tl - s_enc_last_l), (long)(tr - s_enc_last_r),
                  (long)tl, (long)tr);
        s_enc_last_l = tl;
        s_enc_last_r = tr;
        return;
    }
    if (c->argc >= 2U && link_streq(c->argv[1], "TOF")) {
        const uint16_t *d = sensor_hub_tof_ranges();

        link_send("TOF,%u,%u,%u,%u", d[0], d[1], d[2], d[3]);   /* L40, L10, R10, R40 */
        return;
    }
    if (c->argc >= 2U && link_streq(c->argv[1], "LINE")) {
        uint8_t mask = (itr1502_on_tape(LINE_LEFT) ? 1U : 0U) |
                       (itr1502_on_tape(LINE_RIGHT) ? 2U : 0U) |
                       (!LINE_RIGHT_ENABLE ? 16U : 0U);
        bool white = !itr1502_on_tape(LINE_LEFT) && !itr1502_on_tape(LINE_RIGHT);

        link_send("LINE,%u,%u,%d,%u,%u", itr1502_raw(LINE_LEFT), itr1502_raw(LINE_RIGHT),
                  white ? 1 : 0, itr1502_threshold(), (unsigned)mask);
        return;
    }
    if (c->argc >= 2U && link_streq(c->argv[1], "BTN")) {
        link_send("BTN,%u,%u", bsp_btn_start_down() ? 1U : 0U, bsp_btn_mode_down() ? 1U : 0U);
        return;
    }
    if (c->argc >= 2U && link_streq(c->argv[1], "IMU")) {
        pose_t pose;
        char gyro[16], yaw[16];

        odom_get(&pose);
        link_format_float(gyro, sizeof gyro, sensor_hub_gyro_z());
        link_format_float(yaw, sizeof yaw, pose.th * 57.29578f);
        link_send("IMU,%s,%s", gyro, yaw);
        return;
    }
    link_send("NAK,TEST,ARG");
}

/* Dead-man for the bench motor test: the wheels stop 1500 ms after the last
 * $TEST,MOTOR even if the Bluetooth link dies mid-test. */
static void motor_test_tick(void)
{
    if (s_test_mot_on && bsp_millis() - s_test_mot_t0_ms >= 1500U) {
        s_test_mot_on = false;
        control_task_set_mode(CONTROL_COAST);
        hm10_printf("# motor test: dead-man stop\n");
    }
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
            (void)params_set("LINE_THR", (float)itr1502_threshold());
            link_send("ACK,CAL,LINE,%u", itr1502_threshold());
        } else {
            link_send("NAK,CAL,FLOOR");      /* too dark / too few samples: threshold unchanged */
        }
    } else if (c->argc >= 2U && link_streq(c->argv[1], "GYRO")) {
        mpu6050_bias_restart();
        const pose_t zero_pose = { 0.0f, 0.0f, START_HEADING_RAD };
        odom_reset(&zero_pose);
        link_send("ACK,CAL,GYRO,ZERO_YAW");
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
    if (begin_run(false, 0U, "$RUN")) {
        link_send("ACK,RUN");
    } else {
        link_send("NAK,RUN,ESTOP");
    }
}

/* A flash write freezes the speed loop for 1-2 s: the outputs must be braked
 * before that, not left at the last duty. */
static void rec_park_wheels(void)
{
    uint32_t pm = bsp_irq_save();

    control_task_set_twist(0.0f, 0.0f);
    control_task_set_mode(CONTROL_BRAKE);
    drv8833_brake();
    bsp_irq_restore(pm);
    if (s_state == ST_MANUAL || s_state == ST_FINISHED) {
        enter_armed();
    }
}

/* Build the recording and keep it across a power loss: the pack has already
 * worked loose on this car, and lap 2 must still find its path. */
static void rec_finish(void)
{
    if (s_rec_saved) {                  /* the hub repeats a text command */
        link_send("ACK,REC,STOP,%u", (unsigned)path_rec_path()->n);
        return;
    }
    path_rec_stop();
    rec_park_wheels();

    const char *why = path_rec_build();
    if (why != NULL) {
        hm10_printf("# REC refused: %s (%u points). %s\n", why, (unsigned)path_rec_count(),
                    path_rec_path() != NULL ? "The previous path stays." : "No taught path.");
        link_send("NAK,REC,BUILD");
        return;
    }
    const path_t *p = path_rec_path();
    const path_rec_image_t *img = path_rec_image();
    bool stored = bsp_store_write(BSP_STORE_PATH, REC_STORE_MAGIC, p->n, path_rec_crc(img), img, (uint32_t)sizeof(*img));

    s_rec_saved = true;
    hm10_printf("# REC: taught path %u points, %d cm, flash %s. Put the car back on the same spot, $RUN replays it\n",
                (unsigned)p->n, (int)path_length_cm(p), stored ? "ok" : "FAILED: lost at power off");
    link_send("ACK,REC,STOP,%u", (unsigned)p->n);
}

/* Taught path: $REC,START (car on the start line, enters MANUAL), $REC,STOP
 * (builds it, stores it, back to ARMED), $REC,INFO, $REC,CLEAR (back to the
 * golden path), $REC,DUMP[,from]. The dump is paced by rec_dump_service(),
 * because the UART ring drops whatever does not fit. */
static void cmd_rec(const link_cmd_t *c)
{
    if (c->argc >= 2U && link_streq(c->argv[1], "START")) {
        /* The hub repeats a text command for ~0.6 s: a repeat must not move
         * the origin under a car that is already driving away. */
        if (!path_rec_active() || bsp_millis() - s_rec_start_ms > REC_START_REPEAT_MS) {
            enter_manual();
            path_rec_start();
            s_rec_start_ms = bsp_millis();
            s_rec_saved = false;
        }
        link_send("ACK,REC,START");
    } else if (c->argc >= 2U && link_streq(c->argv[1], "STOP")) {
        rec_finish();
    } else if (c->argc >= 2U && link_streq(c->argv[1], "INFO")) {
        const path_t *p = path_rec_path();

        link_send("ACK,REC,INFO,%u,%d,%d", p != NULL ? (unsigned)p->n : 0U, p != NULL ? (int)path_length_cm(p) : 0,
                  bsp_store_read(BSP_STORE_PATH)[0] == REC_STORE_MAGIC);
    } else if (c->argc >= 2U && link_streq(c->argv[1], "CLEAR")) {
        rec_park_wheels();
        path_rec_clear();
        s_rec_saved = false;
        s_pp.path = &g_golden_path;
        s_run_taught = false;
        if (bsp_store_read(BSP_STORE_PATH)[0] == REC_STORE_MAGIC) {
            (void)bsp_store_write(BSP_STORE_PATH, 0U, 0U, 0U, NULL, 0U);
        }
        link_send("ACK,REC,CLEAR");
    } else if (c->argc >= 2U && link_streq(c->argv[1], "DUMP")) {
        uint32_t from = 0U;

        if (c->argc >= 3U && !link_parse_uint(c->argv[2], &from)) {
            link_send("NAK,REC,ARG");
            return;
        }
        path_rec_stop();
        s_dump_i = from;
        s_dump_on = true;
    } else {
        link_send("NAK,REC,ARG");
    }
}

static void rec_dump_service(uint32_t now)
{
    if (!s_dump_on || now - s_dump_ms < REC_DUMP_PERIOD_MS) {
        return;
    }
    s_dump_ms = now;
    if (s_state == ST_RUN || s_state == ST_START_DELAY) {
        s_dump_on = false;
        return;
    }
    uint16_t n = path_rec_count();
    if (s_dump_i >= n) {
        s_dump_on = false;
        link_send("ACK,REC,DUMP,%u", (unsigned)n);
        return;
    }
    const path_pt_t *p = &path_rec_points()[s_dump_i];
    link_send("RP,%lu,%u,%d,%d", UL(s_dump_i), (unsigned)n, (int)p->x_mm, (int)p->y_mm);
    s_dump_i++;
}

static const command_t k_commands[] = {
    { "STOP", CMD_ANY_STATE | CMD_NO_CSUM, cmd_stop },
    { "PING", CMD_ANY_STATE, cmd_ping },
    { "GET",  CMD_ANY_STATE, cmd_get },
    { "TLM",  CMD_ANY_STATE, cmd_tlm },
    { "STAT", CMD_ANY_STATE, cmd_stat },
    { "TEST", CMD_NO_CSUM, cmd_test },
    { "MAN",  CMD_NO_CSUM, cmd_man },
    { "ARM",  CMD_NO_CSUM, cmd_arm },
    { "REC",  0U, cmd_rec },
    { "SET",  CMD_BENCH, cmd_set },
    { "DEF",  CMD_BENCH, cmd_def },
    { "SAVE", CMD_BENCH, cmd_save },
    { "CAL",  CMD_BENCH | CMD_NO_CSUM, cmd_cal },
    { "RUN",  CMD_BENCH | CMD_NO_CSUM, cmd_run },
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
            /* The last field and the bytes after '*' as received: shows a byte lost or added in transit. */
            const char *last = c->argc ? c->argv[c->argc - 1U] : "";
            const char *tail = c->has_checksum ? last + strlen(last) + 1 : "";
            char hex[17] = "";
            for (uint8_t j = 0; tail[j] != '\0' && j < 8U; j++) {
                hex[2U * j] = "0123456789ABCDEF"[(uint8_t)tail[j] >> 4];
                hex[2U * j + 1U] = "0123456789ABCDEF"[(uint8_t)tail[j] & 15U];
            }
            link_send("NAK,%s,CSUM,%s,%s", cmd->name, last, hex);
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

/* ---- binary hub protocol (desktop_hub over the BLE module) ----------------
 * The hub sends DRIVE/BRAKE/SET_SPEED/CALIB_IMU/SET_PID frames and expects the
 * 20-byte telemetry back; binlink.c owns framing, CRC8 and the 500 ms
 * dead-man. Drive frames behave like the ASCII W/A/S/D keys: manual drive
 * only, behind the safety guard. */
static void hub_drive(int8_t sl, int8_t sr, uint8_t flags)
{
    if (s_state == ST_RUN || s_state == ST_START_DELAY || s_state == ST_CALIBRATE) {
        return;                      /* the tracker owns the wheels */
    }
    /* RECOVERY and FINISHED: the run is over, a stick push takes the car
     * back to MANUAL like from ARMED (it used to be ignored in RECOVERY, so
     * the pad looked dead after any aborted run). */
    if (sl == 0 && sr == 0) {
        /* Idle heartbeat: feed the dead-man while in MANUAL, never drag the
         * car out of ARMED - the operator must be able to toggle SW3. */
        if (s_state == ST_MANUAL) {
            control_task_set_twist(0.0f, 0.0f);
            s_manual_cmd_ms = bsp_millis();
            s_manual_moving = false;
        }
        return;
    }
    if (s_state != ST_MANUAL) {
        if (battery_low()) {
            return;                  /* or a held stick restarts a car the battery guard just stopped */
        }
        enter_manual();
    }
    float max_v = (flags & BINLINK_FLAG_TURBO) ? BINLINK_TURBO_CMS : BINLINK_DRIVE_MAX_CMS;
    float pct = (float)s_binlink_speed_pct / 100.0f;
    float vl = (float)sl / 100.0f * max_v * pct;
    float vr = (float)sr / 100.0f * max_v * pct;
    if (path_rec_active()) {
        float top = fabsf(vl) > fabsf(vr) ? fabsf(vl) : fabsf(vr);

        if (top > params()->rec_max_cms) {
            vl *= params()->rec_max_cms / top;
            vr *= params()->rec_max_cms / top;
        }
    }
    float v = (vl + vr) * 0.5f;
    float w = (vr - vl) / WHEEL_TRACK_CM;

    control_task_set_mode(CONTROL_VELOCITY);   /* a failsafe BRAKE may have parked us */
    control_task_set_twist(v, w);
    s_manual_cmd_ms = bsp_millis();
    s_manual_moving = (v != 0.0f || w != 0.0f);
}

static void hub_brake(void)
{
    if (s_state == ST_RUN || s_state == ST_START_DELAY) {
        enter_recovery("remote brake");
    } else if (s_state == ST_MANUAL) {
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_BRAKE);   /* windings shorted: the spec brake */
        s_manual_moving = false;
    }
}

static void hub_set_speed(uint8_t percent)
{
    if (percent >= 10U && percent <= 100U) {
        s_binlink_speed_pct = percent;
    }
}

static void hub_calib(void)
{
    if (s_state == ST_ARMED) {
        enter_calibrate();
    }
}

static void hub_set_pid(uint8_t kp_raw, uint8_t ki_raw, uint8_t kd_raw)
{
    params_set("KP", (float)kp_raw * BINLINK_PID_KP_SCALE);
    params_set("KI", (float)ki_raw * BINLINK_PID_KI_SCALE);
    params_set("KD", (float)kd_raw * BINLINK_PID_KD_SCALE);
}

/* MODE frames: the reliable channel for state changes (the hub repeats a
 * request until it sees the ACK, binlink.c runs each token once). */
static bool hub_mode(uint8_t req, uint8_t arg)
{
    switch (req) {
    case BINLINK_MODE_RUN:
        return HUB_START_ENABLE && s_state == ST_ARMED && begin_run(false, 0U, "hub");
    case BINLINK_MODE_RESUME:
        if (!HUB_START_ENABLE || s_state != ST_RECOVERY) {
            return false;
        }
        if (arg < g_path_num_checkpoints) {
            s_ckpt = arg;
        }
        return begin_run(true, s_ckpt, "hub");
    case BINLINK_MODE_ARM:
        if (s_state == ST_RUN || s_state == ST_START_DELAY) {
            return false;            /* stop a run with BRAKE, not with a mode change */
        }
        leave_manual();
        return true;
    case BINLINK_MODE_MANUAL:
        if (s_state != ST_ARMED) {
            return false;
        }
        enter_manual();
        return true;
    case BINLINK_MODE_CAL_GYRO:
        if (s_state != ST_ARMED) {
            return false;
        }
        mpu6050_bias_restart();
        {
            const pose_t zero_pose = { 0.0f, 0.0f, START_HEADING_RAD };
            odom_reset(&zero_pose);
        }
        hm10_printf("# gyro bias restart, yaw = 0\n");
        return true;
    default:
        return false;
    }
}

/* The hub went silent. Only MANUAL depends on it: an autonomous run has its
 * own safety guard and must not die with a Bluetooth hiccup. */
static void hub_link_lost(void)
{
    if (s_state == ST_MANUAL) {
        control_task_set_twist(0.0f, 0.0f);
        control_task_set_mode(CONTROL_BRAKE);
        s_manual_moving = false;
    }
    hm10_printf("# hub link lost (%s)\n", s_state == ST_MANUAL ? "MANUAL stopped" : "state kept");
}

static const binlink_hooks_t s_binlink_hooks = {
    hub_drive, hub_brake, hub_set_speed, hub_calib, hub_set_pid, hub_mode, hub_link_lost,
};

static void service_link(uint32_t now)
{
    link_cmd_t cmd;
    int budget = 64;                 /* bounded: the tracker must keep running */

    for (int c = hm10_read(); c >= 0 && budget > 0; c = hm10_read()) {
        budget--;
        if (binlink_rx_byte((uint8_t)c, now)) {
            continue;                /* sync / frame byte of the binary protocol */
        }
        link_rx_t r = link_rx_byte((uint8_t)c, now, &cmd);
        if (r == LINK_RX_BUSY) {
            continue;                /* accumulating a '$' command line */
        }
        if (r == LINK_RX_LINE) {
            s_auto_run_armed = false;        /* any laptop/Hub command cancels PWR auto-start */
            on_link_command(&cmd);
            continue;
        }
        /* Once a hub has talked to us it owns the line until the next boot.
         * Single-byte keys need no framing, so a gap in the session would let
         * stray bytes drive the car: a burst of them arrives when BLE connects. */
        if (binlink_seen()) {
            continue;
        }
        if (c == '?') {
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

    if (s_state != ST_CALIBRATE && sensor_hub_pack_present() && sensor_hub_vbat() < VBAT_ERROR_V) {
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
    hm10_init();
    safety_guard_init();
    ui_led_pattern(LED_PATTERN_SOLID);
    bsp_led_set(true);
    s_reset_cause = bsp_reset_cause_take();
    /* SW3 & SW4 broken on PCB: use PWR-ON for AUTO-RUN and Black Pill NRST tap
     * to toggle into BENCH/HUB (persisted in RTC->BKP0R across NRST). */
    {
        uint32_t mode = 0U;
        if (bsp_reset_was_nrst() && bsp_bkp_read(1U) == BOOT_BKP_MAGIC) {
            mode = (bsp_bkp_read(0U) == 0U) ? 1U : 0U;
        }
        bsp_bkp_write(0U, mode);
        bsp_bkp_write(1U, BOOT_BKP_MAGIC);
        s_auto_run_armed = (mode == 0U);
        s_auto_ready_ms = 0U;
    }
    hm10_printf("\n# Mircomouse firmware (" __DATE__ " " __TIME__ ")\n");
    hm10_printf("# BOOT MODE: %s (reset=%s; tap Black Pill NRST to toggle)\n",
                s_auto_run_armed ? "AUTO-RUN (PWR-ON -> run after gyro+2s)" : "BENCH/HUB (stay ARMED)",
                s_reset_cause);
    if (LINK_BENCH_MODE) {
        hm10_printf("# BENCH MODE: $SET/$DEF/$CAL/$RUN accepted (LINK_BENCH_MODE 0 for competition)\n");
    }

    sensor_hub_init();
    sensor_hub_on_tof_sample(on_tof_sample);
    control_task_init();
    {
        const pose_t zero_pose = { 0.0f, 0.0f, START_HEADING_RAD };
        odom_reset(&zero_pose);      /* telemetry yaw reads 0 from boot */
    }
    binlink_init();
    binlink_set_hooks(&s_binlink_hooks);
    drv8833_enable(true);
    print_status();
    {
        const uint32_t *st = bsp_store_read(BSP_STORE_PARAMS);

        if (st[0] == PARAM_STORE_MAGIC && params_import((const float *)&st[3], st[1], st[2])) {
            itr1502_set_threshold((uint16_t)lroundf(params()->line_thr));
            hm10_printf("# saved params loaded\n");
        }
        st = bsp_store_read(BSP_STORE_PATH);
        if (st[0] == REC_STORE_MAGIC && path_rec_load((const path_rec_image_t *)&st[3], (uint16_t)st[1], st[2])) {
            hm10_printf("# taught path loaded: %d cm\n", (int)path_length_cm(path_rec_path()));
        }
    }
    if (!bsp_clock_is_hse()) {
        hm10_printf("# WARNING: HSE failed, running on HSI\n");
    }
    if (!sensor_hub_imu_ok()) {
        hm10_printf("# WARNING: MPU-6050 missing, heading from encoders only\n");
    }
    if (sensor_hub_tof_present_mask() != (1U << TOF_COUNT) - 1U) {
        hm10_printf("# WARNING: ToF sensor(s) missing, mask=0x%X\n", sensor_hub_tof_present_mask());
    }

    s_last_ms = s_last_step_ms = s_slow_ms = s_tlm_ms = bsp_millis();
    loop_stats(s_last_ms, false, true);
    enter_armed();
    bsp_iwdg_start();            /* Start IWDG after all sensors/ToF boot successfully */
}

/* Why the MCU restarted, repeated a few times once the hub is listening: the
 * BLE module drops whatever is sent before a central connects. */
static void report_boot(uint32_t now)
{
    if (s_boot_reports == 0U || !binlink_active(now) || now - s_boot_report_ms < 1000U) {
        return;
    }
    s_boot_report_ms = now;
    s_boot_reports--;
    hm10_printf("# boot: reset=%s, up %lu s\n", s_reset_cause, UL(now / 1000U));
}

void app_loop(void)
{
    bsp_iwdg_feed();
    motor_test_tick();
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
    binlink_service(now, (uint8_t)s_state);   /* failsafe + 10 Hz binary telemetry */
    report_boot(now);
    rec_dump_service(now);

    if (s_tlm_period_ms != 0U && !binlink_active(now) && now - s_tlm_ms >= s_tlm_period_ms) {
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
            hm10_printf("# WARNING: battery low %dmV\n", (int)lroundf(sensor_hub_vbat() * 1000.0f));
        }
    }
}
