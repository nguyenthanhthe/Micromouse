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
 *   gcc -O2 -Iapp -Icontrol -Inavigation -Idrivers tools/host_sim.c tools/test_matrix.c
 *       navigation/golden_path.c navigation/golden_path_data.c navigation/tof_ray.c
 *       control/pure_pursuit.c control/vel_profile.c control/params.c
 *       -lm -o build/host_sim
 *   build/host_sim                       # static map only
 *   build/host_sim matrix                # 12-case hardware/map/software test matrix
 *   build/host_sim 0 0 135 65            # plus an unannounced cube at arena (135, 65) cm
 *   build/host_sim 0.5 1.5               # car put down 0.5 cm to the right and 1.5 deg off
 *
 * The run logic below mirrors step_run() in app/app_fsm.c; keep them in step.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* ---- corridor scenario (argv[1] == "wall") --------------------------------
 * Straight run along a cell centre between two walls one cell (16.8 cm)
 * apart, with the odometry drifting sideways at 0.25 cm/s - what a 0.5 deg
 * heading bias or a wheel-diameter mismatch does to dead reckoning. Reports
 * the true cross-track error with wall re-localization off and on: without
 * it the drift integrates into the tracking error, with it the ToF nudge
 * cancels the drift down to gain/mount tolerance. */

static void corridor_beam(float px, float py, float th, uint8_t sensor, float wall_x, uint16_t *d_mm)
{
    (void)py;                      /* the simulated walls span the whole leg */
    float c = cosf(th), s = sinf(th);
    float bx = px + c * k_mx[sensor] - s * k_my[sensor];
    float a = th + k_ma[sensor];
    float dx = cosf(a);

    *d_mm = VL53L0X_OUT_OF_RANGE;
    if (fabsf(dx) < 1e-6f) {
        return;
    }
    float t = (wall_x - bx) / dx;
    if (t <= 0.0f || t > TOF_RANGE_CM) {
        return;
    }
    *d_mm = (uint16_t)(t * 10.0f);
}

static void run_corridor(bool realign_on)
{
    /* 150 x 2 cm samples of one straight leg: arc length = index * step */
    static path_pt_t c_pts[151];
    static uint8_t c_vmax[151];
    static const uint16_t c_ckpt[1] = { 0U };
    for (int i = 0; i < 151; i++) {
        c_pts[i].x_mm = 0;
        c_pts[i].y_mm = (int16_t)(20 * i);
        c_vmax[i] = 255U;
    }
    const path_t path = { c_pts, c_vmax, c_ckpt, 151U, 20U };
    const float wall_x = 8.4f;     /* walls one 16.8 cm cell apart */
    const float drift = 0.25f;     /* cm/s lateral odometry drift */

    pure_pursuit_t pp = { &path, 0.0f };
    pure_pursuit_out_t out = { 0 };
    pose_t truth = { 0.0f, 0.0f, START_HEADING_RAD };
    pose_t pose = truth;
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, max_xte = 0.0f;
    int step;

    for (step = 0; step < 2000; step++) {
        tof_ray_t ray;

        corridor_beam(truth.x, truth.y, truth.th, TOF_DIAG_LEFT, -wall_x, &ray.d_left_mm);
        corridor_beam(truth.x, truth.y, truth.th, TOF_DIAG_RIGHT, wall_x, &ray.d_right_mm);
        ray.omega_rads = w;

        if (realign_on) {
            (void)tof_wall_realign_step(&ray, &pose, DT);
        }

        float cur_v = fabsf(v_cmd);
        float lookahead = LOOKAHEAD_MIN_CM + LOOKAHEAD_KV_S * cur_v;
        if (lookahead > LOOKAHEAD_MAX_CM) lookahead = LOOKAHEAD_MAX_CM;
        if (lookahead < LOOKAHEAD_MIN_CM) lookahead = LOOKAHEAD_MIN_CM;
        pure_pursuit_update(&pp, &pose, lookahead, v_cmd, &out);
        if (out.done) break;

        float v_target = vel_profile_limit(pp.path, out.s, CRUISE_SPEED_CMS, DECEL_CMS2, A_LAT_MAX_CMS2);
        v_cmd = vel_profile_ramp(v_cmd, v_target, ACCEL_CMS2, DECEL_CMS2, DT);
        float wc = v_cmd * out.curvature;
        if (fabsf(wc) > OMEGA_MAX_RADS) wc = wc > 0.0f ? OMEGA_MAX_RADS : -OMEGA_MAX_RADS;
        v += (v_cmd - v) * (DT / 0.05f);
        w += (wc - w) * (DT / 0.05f);
        truth.x += v * cosf(truth.th) * DT;
        truth.y += v * sinf(truth.th) * DT;
        truth.th = wrap(truth.th + w * DT);
        /* odometry dead-reckons the same motion plus the lateral encoder
         * bias (a slide along the car's left axis) */
        pose.x += (v * cosf(pose.th) - drift * sinf(pose.th)) * DT;
        pose.y += (v * sinf(pose.th) + drift * cosf(pose.th)) * DT;
        pose.th = wrap(pose.th + w * DT);
        if (fabsf(truth.x) > max_xte) max_xte = fabsf(truth.x);
    }
    printf("  realign %s: max XTE %.2f cm, end XTE %+.2f cm, end s %.0f cm\n",
           realign_on ? "ON " : "OFF", (double)max_xte, (double)truth.x, (double)out.s);
}

/* Mirror of the Run-2 bypass in app_fsm.c (bypass_detect / bypass_explains):
 * three in-band forward returns in a row from one front sensor, landing on a
 * candidate spot, swap the tracker onto that spot's pre-computed branch. */
static uint8_t bp_streak[TOF_COUNT];
static int bp_k = -1;

static bool bp_explains(const pose_t *pose, int sensor, uint16_t mm)
{
    float hx, hy;
    if (bp_k < 0) return false;
    tof_ray_hit(pose, (uint8_t)sensor, mm, &hx, &hy);
    float dx = 0.1f * g_candidate_spots[bp_k].x_mm - hx, dy = 0.1f * g_candidate_spots[bp_k].y_mm - hy;
    return dx * dx + dy * dy <= 100.0f;
}

static void bp_detect(pure_pursuit_t *pp, int sensor, uint16_t mm, const pose_t *pose, float t)
{
    if (bp_k >= 0 || pp->path != &g_golden_path || (sensor != 1 && sensor != 2)) return;
    if (mm < 150U || mm > 250U || tof_ray_hits_static(pose, (uint8_t)sensor, mm)) {
        bp_streak[sensor] = 0;
        return;
    }
    if (++bp_streak[sensor] < 3U) return;
    bp_streak[sensor] = 0;
    float hx, hy;
    tof_ray_hit(pose, (uint8_t)sensor, mm, &hx, &hy);
    for (int k = 0; k < g_bypass_count; k++) {
        float dx = 0.1f * g_candidate_spots[k].x_mm - hx, dy = 0.1f * g_candidate_spots[k].y_mm - hy;
        if (dx * dx + dy * dy > 100.0f) continue;
        float dist, s = path_project(&g_bypass_paths[k], pose->x, pose->y, 0.0f, path_length_cm(&g_bypass_paths[k]), &dist);
        if (dist > 8.0f) return;
        pp->path = &g_bypass_paths[k];
        pp->s = s;
        bp_k = k;
        printf("BYPASS %d at t=%.1fs, join %.1f cm off the golden path\n", k, (double)t, (double)dist);
        return;
    }
}

int run_test_matrix(void);

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "matrix") == 0) {
        return run_test_matrix();
    }
    if (argc >= 2 && strcmp(argv[1], "wall") == 0) {
        printf("corridor: straight run, walls 16.8 cm apart, odometry drifts 0.25 cm/s\n");
        run_corridor(false);
        run_corridor(true);
        return 0;
    }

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
    uint16_t last_mm[TOF_COUNT];
    unsigned streak = 0, false_unknown = 0;
    bool halted = false;

    for (int k = 0; k < TOF_COUNT; k++) {
        min_range[k] = TOF_RANGE_CM;
        last_mm[k] = 0xFFFFU;
    }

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
            last_mm[k] = mm;
            bool unknown = mm < TOF_UNKNOWN_HALT_MM && !tof_ray_hits_static(&pose, (uint8_t)k, mm) &&
                           !bp_explains(&pose, k, mm);
            bp_detect(&pp, k, mm, &pose, t);
            if (unknown && n == n_static) false_unknown++;
            if (mm < k_halt_mm[k] || unknown) {
                if (++streak >= TOF_HALT_SAMPLES) halted = true;
            } else if (k == TOF_COUNT - 1) {
                streak = 0;
            }
        }

        /* wall re-localization, exactly as step_run() wires it: only ranges
         * no static cube explains reach it (a cube is not a corridor wall),
         * so on the static map this stays inactive */
        tof_ray_t ray;
        ray.omega_rads = w;
        ray.d_left_mm = last_mm[TOF_DIAG_LEFT];
        ray.d_right_mm = last_mm[TOF_DIAG_RIGHT];
        if (tof_ray_hits_static(&pose, TOF_DIAG_LEFT, ray.d_left_mm)) ray.d_left_mm = VL53L0X_OUT_OF_RANGE;
        if (tof_ray_hits_static(&pose, TOF_DIAG_RIGHT, ray.d_right_mm)) ray.d_right_mm = VL53L0X_OUT_OF_RANGE;
        (void)tof_wall_realign_step(&ray, &pose, DT);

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
