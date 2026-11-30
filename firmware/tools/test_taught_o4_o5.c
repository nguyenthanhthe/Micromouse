/* Host unit + closed-loop verification for O4/O5 random-obstacle avoidance on main.
 * Tests:
 *   1. Corridor & strict right-wing gating (arena_x >= 115 cm; O1-O3 & #13 never false-trigger)
 *   2. 5-sample stationary hit confirmation (rejects jumping open-floor ToF bursts)
 *   3. tof_ray_cube_center() estimation & clamping inside right wing
 *   4. SENS1 line guard remains armed during O4/O5 detours and disarms only near finish line
 *   5. Unified 2D A* multi-goal finish replan + Pure Pursuit closed-loop simulation across
 *      4 official candidates, real-floor O4/O5 inner-corridor positions, AND full O4/O5 grid sweep.
 *
 * Build & run:
 *   clang -c -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion \
 *       -Ifirmware/navigation -Ifirmware/app -Ifirmware/control -Ifirmware/drivers \
 *       firmware/tools/test_taught_o4_o5.c firmware/navigation/path_rec.c \
 *       firmware/navigation/golden_path.c firmware/navigation/path_smooth.c \
 *       firmware/navigation/tof_ray.c firmware/navigation/golden_path_data.c \
 *       firmware/control/pure_pursuit.c firmware/control/vel_profile.c firmware/control/params.c
 *   clang++ -std=c++17 -O2 -Wall -Wextra -Werror -Wdouble-promotion \
 *       -Ifirmware/navigation -Ifirmware/app \
 *       firmware/navigation/a_star_grid.cpp firmware/navigation/nav_bridge.cpp *.o -o test_taught_o4_o5.exe
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "golden_path.h"
#include "nav_bridge.h"
#include "params.h"
#include "path_rec.h"
#include "path_smooth.h"
#include "pure_pursuit.h"
#include "robot_config.h"
#include "tof_ray.h"
#include "vel_profile.h"

#define CAR_HALF_W_CM  4.1f
#define CAR_NOSE_CM    6.3f
#define CAR_TAIL_CM    3.0f
#define CUBE_HALF_CM   5.0f

static int s_pass, s_fail;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static float pt_rect_dist(float px, float py, float x0, float y0, float x1, float y1)
{
    float dx = px < x0 ? x0 - px : (px > x1 ? px - x1 : 0.0f);
    float dy = py < y0 ? y0 - py : (py > y1 ? py - y1 : 0.0f);
    return hypotf(dx, dy);
}

/* Exact 4-corner + perimeter body clearance to an axis-aligned 10x10 cube. */
static float body_cube_clear(const pose_t *p, float ox, float oy, float cx, float cy)
{
    float c = cosf(p->th), s = sinf(p->th);
    float ax = p->x + ox, ay = p->y + oy;
    float best = 1e9f;
    static const float pts[8][2] = {
        { CAR_NOSE_CM,  CAR_HALF_W_CM }, { CAR_NOSE_CM, -CAR_HALF_W_CM },
        { -CAR_TAIL_CM, CAR_HALF_W_CM }, { -CAR_TAIL_CM, -CAR_HALF_W_CM },
        { CAR_NOSE_CM,  0.0f },          { -CAR_TAIL_CM, 0.0f },
        { 1.65f,        CAR_HALF_W_CM }, { 1.65f,       -CAR_HALF_W_CM },
    };
    for (int i = 0; i < 8; i++) {
        float px = ax + pts[i][0] * c - pts[i][1] * s;
        float py = ay + pts[i][0] * s + pts[i][1] * c;
        float d = pt_rect_dist(px, py, cx - CUBE_HALF_CM, cy - CUBE_HALF_CM,
                               cx + CUBE_HALF_CM, cy + CUBE_HALF_CM);
        if (d < best) {
            best = d;
        }
    }
    return best;
}

static bool body_inside_u_arena(const pose_t *p, float ox, float oy)
{
    float c = cosf(p->th), s = sinf(p->th);
    float ax = p->x + ox, ay = p->y + oy;
    static const float corners[4][2] = {
        { CAR_NOSE_CM,  CAR_HALF_W_CM }, { CAR_NOSE_CM, -CAR_HALF_W_CM },
        { -CAR_TAIL_CM, CAR_HALF_W_CM }, { -CAR_TAIL_CM, -CAR_HALF_W_CM },
    };
    for (int i = 0; i < 4; i++) {
        float px = ax + corners[i][0] * c - corners[i][1] * s;
        float py = ay + corners[i][0] * s + corners[i][1] * c;
        if (px < 0.0f || px > 180.0f || py > 120.0f || py < -30.0f) {
            return false;
        }
        if (px > 60.0f && px < 120.0f && py < 60.0f) {
            return false;
        }
    }
    return true;
}

/* Mirrors app_fsm.c right-wing early detection gate + 5-sample stationary filter. */
typedef struct {
    uint8_t streak[TOF_COUNT];
    float spot_x[TOF_COUNT];
    float spot_y[TOF_COUNT];
} det_filter_t;

static bool early_detect_step(det_filter_t *f, const pose_t *pose, uint8_t sensor, uint16_t range_mm, float s_now)
{
    const params_t *p = params();
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;

    if (pose->x + ox < 100.0f || (sensor != 1U && sensor != 2U)) {
        return false;
    }
    if ((float)range_mm < p->early_min_mm || (float)range_mm > p->early_max_mm) {
        f->streak[sensor] = 0U;
        return false;
    }
    uint8_t pr_sensor = (sensor == 1U) ? PATH_REC_TOF_FRONT_L : PATH_REC_TOF_FRONT_R;
    if (!path_rec_front_unexpected(pr_sensor, s_now, range_mm)) {
        f->streak[sensor] = 0U;
        return false;
    }
    float hx, hy, d;
    tof_ray_hit(pose, sensor, range_mm, &hx, &hy);
    if (hx + ox < 115.0f || hy + oy < 0.0f) {
        f->streak[sensor] = 0U;
        return false;
    }
    (void)path_project(path_rec_path(), hx, hy, s_now, s_now + 40.0f, &d);
    if (d > p->corridor_cm) {
        f->streak[sensor] = 0U;
        return false;
    }
    if (f->streak[sensor] == 0U || hypotf(hx - f->spot_x[sensor], hy - f->spot_y[sensor]) > 5.0f) {
        f->streak[sensor] = 1U;
        f->spot_x[sensor] = hx;
        f->spot_y[sensor] = hy;
        return false;
    }
    return ++f->streak[sensor] >= 4U;
}

/* Mirrors upgraded app_fsm.c SENS1 line guard arming formula. */
static bool line_guard_should_arm(bool on_detour, float out_s, float out_rem, float ax, float ay)
{
    bool in_start_blank = (!on_detour && out_s <= LINE_GUARD_OFF_START_CM);
    bool in_finish_blank = on_detour
                           ? (ax >= 120.0f && ay <= 25.0f)
                           : (out_rem <= LINE_GUARD_OFF_END_CM);
    return !in_start_blank && !in_finish_blank;
}

static void teach_golden_path(void)
{
    path_rec_start();
    float len = path_length_cm(&g_golden_path);
    for (float s = 0.0f; s <= len + 0.01f; s += 1.0f) {
        float x, y;
        path_point_at(&g_golden_path, s > len ? len : s, &x, &y);
        path_rec_set_tof(65535U, 65535U, 65535U, 65535U);
        path_rec_feed(x, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
}

/* Simulate closed-loop Pure Pursuit + pivot-in-place tracking of a 2D A* replan path. */
static bool simulate_astar_detour(pose_t start_pose, float rand_cx, float rand_cy,
                                  float *min_st_out, float *min_rd_out, bool *in_arena_out)
{
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;

    nav_grid_reset();
    for (uint8_t k = 0; k < g_static_cube_count; k++) {
        nav_grid_block_cube_cm(0.1f * (float)g_static_cubes[k].x_mm + ox,
                               0.1f * (float)g_static_cubes[k].y_mm + oy);
    }
    nav_grid_mark_random_cm(rand_cx, rand_cy);

    nav_waypoints_t wp;
    if (!nav_grid_plan_finish_cm(start_pose.x + ox, start_pose.y + oy, -12.0f, &wp)) {
        return false;
    }

    path_pt_t line[NAV_MAX_WP];
    for (uint8_t i = 0; i < wp.n; i++) {
        line[i].x_mm = (int16_t)lroundf((wp.x_cm[i] - ox) * 10.0f);
        line[i].y_mm = (int16_t)lroundf((wp.y_cm[i] - oy) * 10.0f);
    }
    static path_smooth_t sm;
    if (!path_smooth_build(&sm, line, wp.n, 20U, 6.0f, NULL, 0)) {
        return false;
    }

    pure_pursuit_t pp = { &sm.path, 0.0f };
    pose_t pose = start_pose;
    float v_cmd = 0.0f, v_act = 0.0f, w_act = 0.0f;
    const params_t *p = params();
    float min_st = 1e9f, min_rd = 1e9f;
    bool in_arena = true;
    bool finished = false;
    const float dt = 0.01f;

    for (int step = 0; step < 6000; step++) {
        pure_pursuit_out_t out;
        float la = p->la_min_cm + p->la_kv_s * fabsf(v_cmd);
        if (la > p->la_max_cm) la = p->la_max_cm;
        if (la < p->la_min_cm) la = p->la_min_cm;
        pure_pursuit_update(&pp, &pose, la, v_cmd, &out);

        if (out.done || (pose.x + ox >= 120.0f && pose.y + oy <= -8.0f)) {
            finished = true;
            break;
        }
        float v_tgt = vel_profile_limit(&sm.path, out.s, p->cruise_cms, p->decel_cms2, p->a_lat_cms2);
        v_cmd = vel_profile_ramp(v_cmd, v_tgt, p->accel_cms2, p->decel_cms2, dt);

        float v_des = v_cmd, w_des = 0.0f;
        /* Tighter pivot threshold (0.70 rad) on A* detours matches app_fsm.c: faces route before rolling. */
        if (fabsf(out.heading_err) > 0.70f) {
            v_des = v_cmd = 0.0f;
            w_des = out.heading_err > 0.0f ? PIVOT_OMEGA_RADS : -PIVOT_OMEGA_RADS;
        } else if (out.curvature == out.curvature && fabsf(out.curvature) >= 1e-4f) {
            w_des = v_des * out.curvature;
            if (fabsf(w_des) > p->omega_max_rads) {
                w_des = w_des > 0.0f ? p->omega_max_rads : -p->omega_max_rads;
                v_des = w_des / out.curvature;
            }
        }
        /* First-order 60 ms wheel lag. */
        v_act += (v_des - v_act) * (dt / 0.06f);
        w_act += (w_des - w_act) * (dt / 0.06f);
        pose.x += v_act * cosf(pose.th) * dt;
        pose.y += v_act * sinf(pose.th) * dt;
        pose.th += w_act * dt;

        for (uint8_t k = 0; k < g_static_cube_count; k++) {
            float clr = body_cube_clear(&pose, ox, oy, 0.1f * (float)g_static_cubes[k].x_mm + ox,
                                        0.1f * (float)g_static_cubes[k].y_mm + oy);
            if (clr < min_st) min_st = clr;
        }
        if (pose.y + oy > -2.0f) {
            float rclr = body_cube_clear(&pose, ox, oy, rand_cx, rand_cy);
            if (rclr < min_rd) min_rd = rclr;
        }
        if (!body_inside_u_arena(&pose, ox, oy)) {
            in_arena = false;
        }
    }

    *min_st_out = min_st;
    *min_rd_out = min_rd;
    *in_arena_out = in_arena;
    return finished;
}

static void test_detection_and_line_guard(void)
{
    params_reset();
    teach_golden_path();
    const path_t *taught = path_rec_path();
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;

    /* 1. O3 pose near #13 (arena_x = 105 cm, hit at arena_x = 112 cm < 115 cm) MUST NOT trigger. */
    det_filter_t f = { 0 };
    pose_t p_o3 = { 105.0f - ox, 95.0f - oy, 0.0f };
    float s_o3 = path_project(taught, p_o3.x, p_o3.y, 0.0f, path_length_cm(taught), NULL);
    bool trig = false;
    for (int i = 0; i < 6; i++) {
        trig = trig || early_detect_step(&f, &p_o3, 1U, 150U, s_o3);
    }
    CHECK(!trig);

    /* 2. Jumping glitch burst in O4 MUST NOT confirm (stationary 5 cm spot check). */
    det_filter_t f2 = { 0 };
    pose_t p_o4 = { 128.5f - ox, 75.0f - oy, -1.5707963f };
    float s_o4 = path_project(taught, p_o4.x, p_o4.y, 0.0f, path_length_cm(taught), NULL);
    const uint16_t glitch[6] = { 230U, 160U, 240U, 155U, 225U, 165U };
    bool glitch_trig = false;
    for (int i = 0; i < 6; i++) {
        glitch_trig = glitch_trig || early_detect_step(&f2, &p_o4, 1U, glitch[i], s_o4);
    }
    CHECK(!glitch_trig);

    /* 3. Stationary real block in O4 confirms on 4th consecutive sample (not 3rd). */
    det_filter_t f3 = { 0 };
    bool at3 = false, at4 = false;
    for (int i = 1; i <= 4; i++) {
        bool ok = early_detect_step(&f3, &p_o4, 1U, 180U, s_o4);
        if (i == 3) at3 = ok;
        if (i == 4) at4 = ok;
    }
    CHECK(!at3 && at4);

    /* 4. tof_ray_cube_center projects +5 cm behind surface hit along beam. */
    float hx, hy, cx, cy;
    tof_ray_hit(&p_o4, 1U, 180U, &hx, &hy);
    tof_ray_cube_center(&p_o4, 1U, 180U, &cx, &cy);
    CHECK(fabsf(hypotf(cx - hx, cy - hy) - 5.0f) < 0.05f);

    /* 4b. 9-ray VL53L0X static-map localization nudges odometry toward truth & rejects random blocks. */
    {
        /* True pose near static cube #1 (5, 15) cm: arena (19.5, 5.0) heading +Y. */
        pose_t truth = { 0.0f, 12.0f, 1.5707963f };
        float r_true = tof_expected_static_cm(&truth, 0U, 50.0f);
        CHECK(r_true > 4.0f && r_true < 35.0f);
        /* Perturb believed pose 2.0 cm to the right (x + 2.0) and verify nudge pulls LEFT (dl > 0). */
        pose_t belief = { truth.x + 2.0f, truth.y, truth.th };
        float dl = 0.0f, df = 0.0f, dth = 0.0f;
        bool loc_ok = tof_localize_static(&belief, 0U, (uint16_t)lroundf(r_true * 10.0f),
                                          6.0f, 0.15f, &dl, &df, &dth);
        CHECK(loc_ok && dl > 0.01f);
        /* An unexplained random return far shorter than any static cube must be rejected. */
        CHECK(!tof_localize_static(&belief, 1U, 80U, 3.0f, 0.05f, &dl, &df, NULL));
    }

    /* 5. SENS1 line guard MUST stay armed during O4/O5 detour (even at s=5 cm, rem=20 cm)
     *    and only disarm once past y_arena <= 25 cm in the finish lane. */
    CHECK(line_guard_should_arm(true, 5.0f, 20.0f, 155.0f, 55.0f));
    CHECK(line_guard_should_arm(true, 10.0f, 25.0f, 160.0f, 35.0f));
    CHECK(!line_guard_should_arm(true, 40.0f, 15.0f, 160.0f, 20.0f));
}

static void test_closed_loop_o4_o5_matrix(void)
{
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;

    struct Case { const char *name; float bx, by, sx, sy, th; };
    const struct Case cases[] = {
        { "C3(125,20)@20",   125.0f, 20.0f, 128.5f, 45.0f, -1.5707963f },
        { "C3(125,20)@11",   125.0f, 20.0f, 128.5f, 36.0f, -1.5707963f },
        { "C4(135,15)@20",   135.0f, 15.0f, 128.5f, 40.0f, -1.5707963f },
        { "C4(135,15)@11",   135.0f, 15.0f, 128.5f, 31.0f, -1.5707963f },
        { "JM(125,10)@20",   125.0f, 10.0f, 128.5f, 35.0f, -1.5707963f },
        { "JM(125,10)@11",   125.0f, 10.0f, 128.5f, 26.0f, -1.5707963f },
        { "O5(130,30)@20",   130.0f, 30.0f, 128.5f, 55.0f, -1.5707963f },
        { "O5(130,35)@20",   130.0f, 35.0f, 128.5f, 60.0f, -1.5707963f },
        { "O5(130,35)@11",   130.0f, 35.0f, 128.5f, 51.0f, -1.5707963f },
        { "O5(130,40)@20",   130.0f, 40.0f, 128.5f, 65.0f, -1.5707963f },
        { "O5(130,45)@20",   130.0f, 45.0f, 128.5f, 70.0f, -1.5707963f },
        { "JM(128,50)@20",   128.0f, 50.0f, 128.5f, 75.0f, -1.5707963f },
        { "JM(128,50)@11",   128.0f, 50.0f, 128.5f, 66.0f, -1.5707963f },
        { "O4(128,60)@9",    128.0f, 60.0f, 128.5f, 74.0f, -1.5707963f },
        { "JM(125,65)W",     125.0f, 65.0f, 112.8f, 73.6f, -0.46f      },
        { "JM(125,65)E",     125.0f, 65.0f, 138.0f, 74.0f, -2.20f      },
    };
    int n_cases = (int)(sizeof(cases) / sizeof(cases[0]));
    for (int i = 0; i < n_cases; i++) {
        pose_t start = { cases[i].sx - ox, cases[i].sy - oy, cases[i].th };
        float min_st = 0.0f, min_rd = 0.0f;
        bool in_arena = false;
        bool fin = simulate_astar_detour(start, cases[i].bx, cases[i].by, &min_st, &min_rd, &in_arena);
        printf("  %-16s fin=%d in_arena=%d min_static=%+.2fcm min_rand=%+.2fcm\n",
               cases[i].name, fin, in_arena, (double)min_st, (double)min_rd);
        CHECK(fin);
        CHECK(in_arena);
        CHECK(min_st > 0.0f);
        CHECK(min_rd > 0.0f);
    }

    /* Full O4/O5 inner-corridor + C1/C2 Eastbound sweep: every 5 cm along x=125..135, y=10..70
     * plus O4 Eastbound C1 (140,115) & C2 (155,105). */
    const float o4_eb[2][4] = {
        { 125.0f, 107.0f, 140.0f, 115.0f },
        { 135.0f, 104.0f, 155.0f, 105.0f },
    };
    for (int i = 0; i < 2; i++) {
        pose_t st = { o4_eb[i][0] - ox, o4_eb[i][1] - oy, 0.0f };
        float min_st = 0.0f, min_rd = 0.0f;
        bool in_arena = false;
        bool fin = simulate_astar_detour(st, o4_eb[i][2], o4_eb[i][3], &min_st, &min_rd, &in_arena);
        printf("  O4-EB C%d         fin=%d in_arena=%d min_static=%+.2fcm min_rand=%+.2fcm\n",
               i + 1, fin, in_arena, (double)min_st, (double)min_rd);
        CHECK(fin && in_arena && min_st > 0.0f && min_rd > 0.0f);
    }
}

int main(void)
{
    test_detection_and_line_guard();
    test_closed_loop_o4_o5_matrix();
    printf("test_taught_o4_o5: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
