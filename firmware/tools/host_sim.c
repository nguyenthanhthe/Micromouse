/* Host-side check of the Run-2 navigation code (no hardware needed).
 *
 * Drives an ideal differential-drive robot through all 9 cube configurations
 * using the real firmware modules (path library, pure pursuit, speed profile,
 * ToF voting) and a ray-cast ToF model, and reports whether each run votes
 * correctly, stays clear of the cubes and finishes.
 *
 *   cd firmware
 *   gcc -O2 -Iapp -Icontrol -Inavigation tools/host_sim.c navigation/path_library_9cases.c
 *       navigation/path_library_9cases_data.c navigation/tof_voting.c
 *       control/pure_pursuit.c control/vel_profile.c -lm -o build/host_sim
 *   build/host_sim
 *
 * The run logic below mirrors step_run() in app/app_fsm.c; keep them in step.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "path_library_9cases.h"
#include "pure_pursuit.h"
#include "robot_config.h"
#include "tof_voting.h"
#include "vel_profile.h"

#define DT          0.01f
#define TOF_PERIOD  3          /* steps between samples of one sensor (30 ms) */
#define TOF_RANGE_CM 120.0f

static const float k_mx[TOF_COUNT] = TOF_MOUNT_X_CM, k_my[TOF_COUNT] = TOF_MOUNT_Y_CM, k_ma[TOF_COUNT] = TOF_MOUNT_ANGLE_RAD;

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

static int run_case(int a, int b)
{
    cube_t cubes[16];
    int n = 0;
    for (int i = 0; i < g_static_cube_count; i++) cubes[n++] = (cube_t){ 0.1f * g_static_cubes[i].x_mm, 0.1f * g_static_cubes[i].y_mm };
    cubes[n++] = (cube_t){ 0.1f * g_box_a_spots[a].x_mm, 0.1f * g_box_a_spots[a].y_mm };
    cubes[n++] = (cube_t){ 0.1f * g_box_b_spots[b].x_mm, 0.1f * g_box_b_spots[b].y_mm };

    uint8_t spot_a = VOTE_DEFAULT_A, spot_b = VOTE_DEFAULT_B;
    bool dec_a = false, dec_b = false, forced = false;
    float s_dec_a = -1.0f, s_dec_b = -1.0f, held_s = 0.0f;
    unsigned hold_ms = 0;
    pure_pursuit_t pp;
    pure_pursuit_out_t out;
    pose_t pose;
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, max_xte = 0.0f, min_clear = 1e9f, t = 0.0f;

    tof_voting_reset();
    pp.path = path_lib_get(spot_a, spot_b);
    pp.s = 0.0f;
    path_point_at(pp.path, 0.0f, &pose.x, &pose.y);
    pose.th = START_HEADING_RAD;

    for (int step = 0; step < 12000; step++, t += DT) {
        /* sensors */
        for (int k = 0; k < TOF_COUNT; k++) {
            if ((step + k) % TOF_PERIOD) continue;
            float c = cosf(pose.th), s = sinf(pose.th);
            float px = pose.x + c * k_mx[k] - s * k_my[k], py = pose.y + s * k_mx[k] + c * k_my[k];
            float best = TOF_RANGE_CM;
            /* The sensor reports the nearest surface inside its cone. */
            for (int f = -4; f <= 4; f++) {
                float ang = pose.th + k_ma[k] + (float)f * (TOF_HALF_FOV_RAD / 4.0f);
                float dx = cosf(ang), dy = sinf(ang);
                for (int i = 0; i < n; i++) {
                    float r = ray_cube(px, py, dx, dy, cubes[i]);
                    if (r >= 0.0f && r < best) best = r;
                }
            }
            tof_voting_feed(&pose, (uint8_t)k, best < TOF_RANGE_CM ? (uint16_t)(best * 10.0f) : 0xFFFFU);
        }

        /* votes -> path */
        bool sw = false;
        if (!dec_a && tof_voting_decided(BOX_A)) { spot_a = tof_voting_spot(BOX_A); dec_a = sw = true; s_dec_a = pp.s; hold_ms = 0; }
        if (!dec_b && tof_voting_decided(BOX_B)) { spot_b = tof_voting_spot(BOX_B); dec_b = sw = true; s_dec_b = pp.s; hold_ms = 0; }
        if (sw) pure_pursuit_set_path(&pp, path_lib_get(spot_a, spot_b), &pose, pp.s, 40.0f);

        pure_pursuit_update(&pp, &pose, LOOKAHEAD_CM, &out);
        if (out.cross_track > max_xte) max_xte = out.cross_track;
        for (int i = 0; i < n; i++) {
            float d = dist_cube(pose.x, pose.y, cubes[i]);
            if (d < min_clear) min_clear = d;
        }
        if (out.done) break;

        /* commit caps */
        float v_cap = CRUISE_SPEED_CMS;
        for (int box = 0; box < 2; box++) {
            bool *dec = box ? &dec_b : &dec_a;
            uint8_t *spot = box ? &spot_b : &spot_a;
            float s_commit = 0.1f * (float)(box ? pp.path->s_commit_b_mm : pp.path->s_commit_a_mm);
            if (*dec) continue;
            float dist = s_commit - VOTE_COMMIT_MARGIN_CM - out.s;
            if (dist <= 0.0f) {
                hold_ms += 10; held_s += DT;
                if (hold_ms >= VOTE_HOLD_MS) {
                    *spot = tof_voting_force(box ? BOX_B : BOX_A, box ? VOTE_DEFAULT_B : VOTE_DEFAULT_A);
                    *dec = true; forced = true; hold_ms = 0;
                    if (box) s_dec_b = out.s; else s_dec_a = out.s;
                    pure_pursuit_set_path(&pp, path_lib_get(spot_a, spot_b), &pose, pp.s, 40.0f);
                }
                v_cap = 0.0f;
            } else {
                float cap = sqrtf(2.0f * DECEL_CMS2 * dist);
                if (cap < v_cap) v_cap = cap;
            }
        }

        float v_target = vel_profile_limit(pp.path, out.s, v_cap, DECEL_CMS2);
        v_cmd = vel_profile_ramp(v_cmd, v_target, ACCEL_CMS2, DECEL_CMS2, DT);
        float vc = v_cmd, wc;
        if (v_cap > 0.0f && fabsf(out.heading_err) > PIVOT_HEADING_ERR_RAD) {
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

    /* A forced (timed-out) vote is a designed fallback: it passes if the guess was right. */
    bool ok = out.done && dec_a && dec_b && spot_a == a && spot_b == b && min_clear >= 5.5f;
    printf(" %d %d  %s  t=%5.1fs  vote A=%d@%3.0fcm B=%d@%3.0fcm  hold=%.1fs%s  xte=%.1fcm  cube-clr=%.1fcm\n", a + 1, b + 4,
           ok ? "OK  " : "FAIL", (double)t, spot_a + 1, (double)s_dec_a, spot_b + 4, (double)s_dec_b, (double)held_s,
           forced ? " FORCED" : "", (double)max_xte, (double)min_clear);
    return ok ? 0 : 1;
}

int main(void)
{
    int fails = 0;
    printf(" A B  result\n");
    for (int a = 0; a < 3; a++) {
        for (int b = 0; b < 3; b++) {
            fails += run_case(a, b);
        }
    }
    printf("%d of 9 configurations failed\n", fails);
    return fails ? 1 : 0;
}
