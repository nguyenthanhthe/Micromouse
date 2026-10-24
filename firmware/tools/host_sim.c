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
