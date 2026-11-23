/* Host unit test for Option-1 taught-path corridor & O4/O5 detour geometry.
 *
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion
 *       -Ifirmware/navigation -Ifirmware/app -Ifirmware/control -Ifirmware/drivers
 *       firmware/tools/test_taught_o4_o5.c firmware/navigation/path_rec.c
 *       firmware/navigation/golden_path.c firmware/navigation/path_smooth.c
 *       firmware/navigation/tof_ray.c firmware/navigation/golden_path_data.c
 *       firmware/control/params.c -lm -o test_taught_o4_o5.exe
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "golden_path.h"
#include "params.h"
#include "path_rec.h"
#include "path_smooth.h"
#include "robot_config.h"
#include "tof_ray.h"

#define CAR_HALF_WIDTH_CM 4.1f
#define CUBE_HALF_CM      5.0f

static int s_pass, s_fail;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

typedef struct {
    float x, y;
} pt2_t;

static float point_rect_dist(float px, float py, float x0, float y0, float x1, float y1)
{
    float dx = px < x0 ? x0 - px : (px > x1 ? px - x1 : 0.0f);
    float dy = py < y0 ? y0 - py : (py > y1 ? py - y1 : 0.0f);

    return hypotf(dx, dy);
}

static float cube_body_clear(float px, float py, float cx, float cy)
{
    return point_rect_dist(px, py, cx - CUBE_HALF_CM, cy - CUBE_HALF_CM,
                           cx + CUBE_HALF_CM, cy + CUBE_HALF_CM) - CAR_HALF_WIDTH_CM;
}

/* Exact copy of taught_early_detect gate in app_fsm.c. */
static bool early_detect_allowed(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float s_now)
{
    const params_t *p = params();

    if (pose->x <= 85.0f || (sensor != 1U && sensor != 2U)) {
        return false;
    }
    if ((float)range_mm < p->early_min_mm || (float)range_mm > p->early_max_mm) {
        return false;
    }
    uint8_t pr_sensor = (sensor == 1U) ? PATH_REC_TOF_FRONT_L : PATH_REC_TOF_FRONT_R;
    if (!path_rec_front_unexpected(pr_sensor, s_now, range_mm)) {
        return false;
    }
    float hx, hy, d;
    tof_ray_hit(pose, sensor, range_mm, &hx, &hy);
    (void)path_project(path_rec_path(), hx, hy, s_now, s_now + 40.0f, &d);
    return d <= p->corridor_cm;
}

/* Exact copy of taught_detour() logic from app_fsm.c for O4/O5 analysis. */
static bool run_taught_detour_model(const path_t *taught, pose_t pose, float hx, float hy,
                                    path_smooth_t *out, float *rejoin_out, int *side_out, int *zone_out)
{
    const float len = path_length_cm(taught);
    const float s = path_project(taught, pose.x, pose.y, 0.0f, len, NULL);
    const float rem = len - s;
    path_pt_t line[PATH_REC_DETOUR_WP];
    float rejoin = 0.0f;
    bool built = false;
    int side = 1;

    if (pose.x > 85.0f && (rem < 55.0f || pose.y < 55.0f)) {
        *zone_out = 5;
        float push = (rem < 55.0f ? rem : 55.0f) + 15.0f;
        float radius_o5 = 8.0f;
        line[0].x_mm = (int16_t)lroundf(pose.x * 10.0f);
        line[0].y_mm = (int16_t)lroundf(pose.y * 10.0f);
        if (pose.x < 128.0f) {
            float y_slot = (pose.y > 41.5f) ? 39.5f : fminf(pose.y, 39.5f);
            float x1 = (pose.y > 41.5f) ? pose.x : 0.5f * (pose.x + 140.5f);
            float yf = pose.y - push;
            line[1].x_mm = (int16_t)lroundf(x1 * 10.0f);
            line[1].y_mm = (int16_t)lroundf(y_slot * 10.0f);
            line[2].x_mm = 1405;
            line[2].y_mm = (int16_t)lroundf(y_slot * 10.0f);
            line[3].x_mm = 1405;
            line[3].y_mm = (int16_t)lroundf(yf * 10.0f);
            side = 1;
            radius_o5 = 6.0f;
        } else {
            float c = cosf(pose.th), st = sinf(pose.th);
            float wide = -12.0f;
            side = -1;
            line[1].x_mm = (int16_t)lroundf((pose.x - st * wide + c * 6.0f) * 10.0f);
            line[1].y_mm = (int16_t)lroundf((pose.y + c * wide + st * 6.0f) * 10.0f);
            line[2].x_mm = (int16_t)lroundf((pose.x - st * wide + c * 22.0f) * 10.0f);
            line[2].y_mm = (int16_t)lroundf((pose.y + c * wide + st * 22.0f) * 10.0f);
            line[3].x_mm = (int16_t)lroundf((pose.x - st * wide + c * push) * 10.0f);
            line[3].y_mm = (int16_t)lroundf((pose.y + c * wide + st * push) * 10.0f);
        }
        rejoin = len;
        built = path_smooth_build(out, line, PATH_REC_DETOUR_WP, 20U, radius_o5, NULL, 0);
    } else if (pose.x > 85.0f && pose.y >= 55.0f) {
        *zone_out = 4;
        bool eastbound = cosf(pose.th) > 0.5f;
        side = eastbound ? -1 : ((pose.x < 128.0f) ? 1 : -1);
        float th_det = eastbound ? fminf(pose.th, 0.0f) : pose.th;
        built = path_rec_detour_line(pose.x, pose.y, th_det, hx, hy, side, line, &rejoin) &&
                path_smooth_build(out, line, PATH_REC_DETOUR_WP, 20U, 8.0f, NULL, 0);
        if (!built) {
            float c = cosf(th_det), st = sinf(th_det);
            float wide = 12.0f * (float)side;
            line[0].x_mm = (int16_t)lroundf(pose.x * 10.0f);
            line[0].y_mm = (int16_t)lroundf(pose.y * 10.0f);
            line[1].x_mm = (int16_t)lroundf((pose.x - st * wide + c * 6.0f) * 10.0f);
            line[1].y_mm = (int16_t)lroundf((pose.y + c * wide + st * 6.0f) * 10.0f);
            line[2].x_mm = (int16_t)lroundf((pose.x - st * wide + c * 28.0f) * 10.0f);
            line[2].y_mm = (int16_t)lroundf((pose.y + c * wide + st * 28.0f) * 10.0f);
            float rejoin_s = s + 42.0f;
            if (rejoin_s > len) { rejoin_s = len; }
            float rx, ry;
            path_point_at(taught, rejoin_s, &rx, &ry);
            line[3].x_mm = (int16_t)lroundf(rx * 10.0f);
            line[3].y_mm = (int16_t)lroundf(ry * 10.0f);
            rejoin = rejoin_s;
            built = path_smooth_build(out, line, PATH_REC_DETOUR_WP, 20U, 8.0f, NULL, 0);
        }
    } else {
        *zone_out = 0;
        return false;
    }

    *rejoin_out = rejoin;
    *side_out = side;
    return built;
}

/* Build a smooth U-shaped taught path from start (0,0) through an arena right-leg x_lane (cm). */
static void teach_u_path(float x_lane_arena, float top_y_arena)
{
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;
    const float x_start = x_lane_arena - ox;
    const float y_top = top_y_arena - oy;
    const float y_goal = 0.0f - oy; /* finish line arena y = 0 -> start y = +7.0, extend past finish */

    path_rec_start();
    /* Leg 1: up left corridor from (0,0) to (0, 107) */
    for (int i = 0; i <= 107; i++) {
        path_rec_set_tof(65535U, 65535U, 65535U, 65535U);
        path_rec_feed(0.0f, (float)i);
    }
    /* Top bridge: across to (x_start, y_top) */
    int n_top = (int)lroundf(x_start);
    for (int i = 1; i <= n_top; i++) {
        float t = (float)i / (float)n_top;
        path_rec_set_tof(65535U, 65535U, 65535U, 65535U);
        path_rec_feed(t * x_start, 107.0f + t * (y_top - 107.0f));
    }
    /* Right leg: down x_start from y_top to y_goal - 10.0 (car fully past finish) */
    float y_end = y_goal - 10.0f;
    int n_down = (int)lroundf(y_top - y_end);
    for (int i = 1; i <= n_down; i++) {
        path_rec_set_tof(65535U, 65535U, 65535U, 65535U);
        path_rec_feed(x_start, y_top - (float)i);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
}

static void test_corridor_and_o13_gating(void)
{
    params_reset();
    CHECK(fabsf(params()->corridor_cm - 5.5f) < 1e-4f);

    /* Teach straight path up +Y along x = 0, then a right-leg segment at x = 109. */
    teach_u_path(128.5f, 100.0f);
    const path_t *taught = path_rec_path();
    CHECK(taught != NULL);

    /* Front-L (+10 deg) at (0, 50) facing +Y sees a hit at ~5.0 cm left of path: caught by 5.5f. */
    pose_t p_o1 = { 0.0f, 50.0f, 1.5707963f };
    float s_o1 = path_project(taught, p_o1.x, p_o1.y, 0.0f, path_length_cm(taught), NULL);
    /* Front-L mount x=5.56, y=1.98, +10 deg; at 180 mm, hit y_car = 1.98 + 18*sin(10deg) = 5.10 cm left. */
    float hx, hy, d;
    tof_ray_hit(&p_o1, 1U, 180U, &hx, &hy);
    (void)path_project(taught, hx, hy, s_o1, s_o1 + 40.0f, &d);
    CHECK(d > 3.5f && d <= params()->corridor_cm);
    /* And because pose.x <= 85 cm (O1-O3), early detour MUST be blocked! */
    CHECK(!early_detect_allowed(&p_o1, 1U, 180U, s_o1));

    /* At pose.x = 85.0 cm (still O3), still blocked. */
    pose_t p_o3 = { 85.0f, 95.0f, 0.0f };
    float s_o3 = path_project(taught, p_o3.x, p_o3.y, 0.0f, path_length_cm(taught), NULL);
    CHECK(!early_detect_allowed(&p_o3, 1U, 180U, s_o3));

    /* On right leg (pose.x = 109.0 > 85.0) heading South, off-center cube edge 5.0 cm away is caught,
     * while an object 7.0 cm to the side is rejected. */
    pose_t p_o4 = { 109.0f, 80.0f, -1.5707963f };
    float s_o4 = path_project(taught, p_o4.x, p_o4.y, 0.0f, path_length_cm(taught), NULL);
    /* With Front-L at +10 deg, 175 mm gives lateral offset 1.98 + 17.5*sin(10deg) = 5.02 cm. */
    CHECK(early_detect_allowed(&p_o4, 1U, 175U, s_o4));

    /* Object > 6.5 cm off path (e.g. 280 mm on Front-L -> lateral ~6.84 cm, check corridor dist). */
    tof_ray_hit(&p_o4, 1U, 280U, &hx, &hy);
    (void)path_project(taught, hx, hy, s_o4, s_o4 + 40.0f, &d);
    CHECK(d > params()->corridor_cm);
}

static void check_detour_clearance(const char *label, const path_t *taught, const path_smooth_t *detour,
                                   float rejoin_s, float rand_cx_arena, float rand_cy_arena, int zone)
{
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;
    float min_static_clr = 1e9f;
    float min_rand_clr = 1e9f;
    float min_wall_clr = 1e9f;
    float max_fence = 0.0f;

    const char *worst_obj = "?";
    float worst_ax = 0.0f, worst_ay = 0.0f;
    for (uint16_t i = 0; i < detour->path.n; i++) {
        float sx = 0.1f * (float)detour->path.pts[i].x_mm;
        float sy = 0.1f * (float)detour->path.pts[i].y_mm;
        float ax = sx + ox;
        float ay = sy + oy;

        /* 1. Fence distance to taught path */
        float fd = 0.0f;
        (void)path_project(taught, sx, sy, 0.0f, path_length_cm(taught), &fd);
        if (fd > max_fence) {
            max_fence = fd;
        }

        /* 2. Static cubes #14..#17 (indices 13..16) & all static cubes */
        for (uint8_t k = 0; k < g_static_cube_count; k++) {
            float scx = 0.1f * (float)g_static_cubes[k].x_mm + ox;
            float scy = 0.1f * (float)g_static_cubes[k].y_mm + oy;
            float clr = cube_body_clear(ax, ay, scx, scy);
            if (clr < min_static_clr) {
                min_static_clr = clr;
                worst_obj = (k == 12U) ? "#13" : (k == 13U) ? "#14" : (k == 14U) ? "#15" : (k == 15U) ? "#16" : (k == 16U) ? "#17" : "static";
                worst_ax = ax;
                worst_ay = ay;
            }
        }

        /* 3. Random cube clearance (skip final punch points already beyond finish y <= 0) */
        if (ay > 0.0f) {
            float rclr = cube_body_clear(ax, ay, rand_cx_arena, rand_cy_arena);
            if (rclr < min_rand_clr) {
                min_rand_clr = rclr;
            }
        }

        /* 4. Arena walls & forbidden center U-void (x in [60,120], y in [0,60]) */
        float w_right = (180.0f - ax) - CAR_HALF_WIDTH_CM;
        float w_top = (120.0f - ay) - CAR_HALF_WIDTH_CM;
        float w_uvoid = point_rect_dist(ax, ay, 60.0f, 0.0f, 120.0f, 60.0f) - CAR_HALF_WIDTH_CM;
        float wmin = fminf(w_right, fminf(w_top, w_uvoid));
        if (wmin < min_wall_clr) {
            min_wall_clr = wmin;
        }
    }

    float fence_limit = (zone == 5 && rejoin_s >= path_length_cm(taught) - 2.0f)
                        ? fmaxf(params()->fence_run_cm, 38.0f)
                        : params()->fence_run_cm;

    printf("  %-26s zone=O%d min_static=%.2f(%s@%.1f,%.1f) min_rand=%.2f min_wall=%.2f max_fence=%.2f (lim=%.1f)\n",
           label, zone, (double)min_static_clr, worst_obj, (double)worst_ax, (double)worst_ay,
           (double)min_rand_clr, (double)min_wall_clr, (double)max_fence, (double)fence_limit);

    CHECK(min_static_clr >= 0.5f);
    CHECK(min_rand_clr >= 0.5f);
    CHECK(min_wall_clr >= 0.5f);
    CHECK(max_fence <= fence_limit);
}

static void test_o4_o5_detour_matrix(void)
{
    const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
    const float oy = 0.1f * (float)g_path_origin_arena.y_mm;
    const float offsets[3] = { -5.0f, 0.0f, 5.0f };

    /* 4 official random candidates (arena coordinates):
     * C1 (140, 115) in O4, C2 (155, 105) in O4, C3 (125, 20) in O5, C4 (135, 15) in O5 */
    for (int k = 0; k < 4; k++) {
        float cx = 0.1f * (float)g_candidate_spots[k].x_mm + ox;
        float cy = 0.1f * (float)g_candidate_spots[k].y_mm + oy;

        for (int oi = 0; oi < 3; oi++) {
            float off = offsets[oi];
            float lane_x = cx + off;
            /* Keep taught lane strictly inside right branch clear of walls and #14..#17. */
            if (lane_x < 126.0f) { lane_x = 126.0f; }
            if (lane_x > 164.0f) { lane_x = 164.0f; }
            /* Avoid centering taught lane right through #15 (145,45) or #17 (145,15) when testing O5. */
            if (k >= 2 && lane_x > 134.0f) { lane_x = 134.0f; }

            float top_y = (k < 2) ? (cy + 3.0f) : 100.0f;
            if (top_y > 113.0f) { top_y = 113.0f; }
            teach_u_path(lane_x, top_y);
            const path_t *taught = path_rec_path();

            /* Realistic approach pose ~18-20 cm ahead of the cube face, clear of static cubes & walls. */
            pose_t pose;
            float hx_s, hy_s;
            if (k == 0) {
                /* C1(140,115): car has cleared #13(115,115) [x<=120] and approaches Eastbound at ax>=125. */
                float ax_p = 125.0f;
                float ay_p = 107.0f + off * 0.4f;
                pose.x = ax_p - ox;
                pose.y = ay_p - oy;
                pose.th = 0.0f;
                hx_s = (cx - 5.0f) - ox;
                hy_s = cy - oy;
            } else if (k == 1) {
                /* C2(155,105): approached Eastbound/SE from W/NW after clearing #13 & #14. */
                float ax_p = 135.0f;
                float ay_p = 104.0f + off * 0.6f;
                pose.x = ax_p - ox;
                pose.y = ay_p - oy;
                pose.th = -0.15f;
                hx_s = (cx - 5.0f) - ox;
                hy_s = cy - oy;
            } else {
                pose.x = lane_x - ox;
                pose.y = (cy + 22.0f) - oy;
                pose.th = -1.5707963f; /* heading South down right branch */
                hx_s = cx - ox;
                hy_s = (cy + 5.0f) - oy;
            }

            static path_smooth_t out;
            float rejoin = 0.0f;
            int side = 0, zone = 0;
            bool ok = run_taught_detour_model(taught, pose, hx_s, hy_s, &out, &rejoin, &side, &zone);
            char lbl[48];
            snprintf(lbl, sizeof(lbl), "C%d(%.0f,%.0f) off=%+.0f", k + 1, (double)cx, (double)cy, (double)off);
            CHECK(ok);
            if (ok) {
                check_detour_clearance(lbl, taught, &out, rejoin, cx, cy, zone);
            }
        }
    }

    /* Additional Southbound O4 checks (both inner lane side=+1 and outer lane side=-1). */
    const float sb_lanes[2] = { 138.0f, 156.0f };
    for (int i = 0; i < 2; i++) {
        float lx = sb_lanes[i];
        teach_u_path(lx, 102.0f);
        const path_t *taught = path_rec_path();
        pose_t pose = { lx - ox, 95.0f - oy, -1.5707963f };
        float hx_s = lx - ox;
        float hy_s = 78.0f - oy; /* cube centered at (lx, 73) */
        static path_smooth_t out_sb;
        float rejoin = 0.0f;
        int side = 0, zone = 0;
        bool ok = run_taught_detour_model(taught, pose, hx_s, hy_s, &out_sb, &rejoin, &side, &zone);
        CHECK(ok && zone == 4 && side == (i == 0 ? 1 : -1));
        if (ok) {
            char lbl[48];
            snprintf(lbl, sizeof(lbl), "O4-South(%.0f,73)", (double)lx);
            check_detour_clearance(lbl, taught, &out_sb, rejoin, lx, 73.0f, zone);
        }
    }
}

int main(void)
{
    test_corridor_and_o13_gating();
    test_o4_o5_detour_matrix();
    printf("test_taught_o4_o5: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
