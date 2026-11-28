/* Host test for the A* grid planner (no hardware): builds arenas, plans,
 * and checks the path actually avoids the blocked cells and reaches the
 * goal. Mirrors tools/test_matrix.c in spirit.
 *
 * Build:  g++ -std=c++17 -Wall -Wextra -Wdouble-promotion -Werror \
 *           -I../navigation test_a_star.cpp ../navigation/a_star_grid.cpp \
 *           ../navigation/nav_bridge.cpp -o test_a_star
 */
#include <cmath>
#include <cstdio>

#include "a_star_grid.hpp"
#include "golden_path.h"
#include "nav_bridge.h"

using astar::kArenaHCm;
using astar::kArenaWCm;
using astar::kCellCm;
using astar::kGridNX;
using astar::kGridNY;
using astar::kX0Cm;
using astar::kY0Cm;
using astar::Planner;

static int g_fail;

static void check(bool ok, const char *what)
{
    if (!ok) {
        g_fail++;
        std::printf("FAIL: %s\n", what);
    } else {
        std::printf("pass: %s\n", what);
    }
}

/* Sample the polyline at 0.25 cm and require every sample to sit in a free
 * cell (the occupancy map already carries the robot inflation). */
static bool pathClear(const Planner &p, const astar::Waypoints &wp)
{
    for (uint8_t k = 1; k < wp.n; k++) {
        float x0 = wp.x_cm[k - 1], y0 = wp.y_cm[k - 1];
        float dx = wp.x_cm[k] - x0, dy = wp.y_cm[k] - y0;
        float dist = std::sqrt(dx * dx + dy * dy);
        int n = (int)(dist / 0.25f) + 1;
        for (int i = 0; i <= n; i++) {
            float t = (float)i / (float)n;
            float x = x0 + dx * t, y = y0 + dy * t;
            int ix = (int)((x - kX0Cm) / kCellCm);
            int iy = (int)((y - kY0Cm) / kCellCm);
            if (ix < 0 || ix >= kGridNX || iy < 0 || iy >= kGridNY) {
                return false;
            }
            if (p.blockedCellPublic(ix, iy)) {
                return false;
            }
        }
    }
    return true;
}

int main()
{
    /* 1. Clear arena: straight two-point path, exact end points. */
    {
        Planner p;
        p.reset();
        astar::Waypoints wp;
        bool ok = p.plan(20.0f, 20.0f, 160.0f, 100.0f, wp);
        check(ok, "clear arena: plan found");
        check(ok && wp.n >= 2 && std::fabs(wp.x_cm[0] - 20.0f) < 0.01f &&
                  std::fabs(wp.y_cm[0] - 20.0f) < 0.01f &&
                  std::fabs(wp.x_cm[wp.n - 1] - 160.0f) < 0.01f &&
                  std::fabs(wp.y_cm[wp.n - 1] - 100.0f) < 0.01f,
              "clear arena: exact end points");
        check(ok && pathClear(p, wp), "clear arena: path stays free");
    }

    /* 2. Wall of cubes across the arena with one gap: the path must use the
     * gap and never cross a blocked cell. */
    {
        Planner p;
        p.reset();
        p.blockArenaBorderCm(4.0f);
        for (float y = 10.0f; y <= 110.0f; y += 12.0f) {
            if (y > 50.0f && y < 70.0f) {
                continue;                    /* the gap */
            }
            p.blockRectCm(90.0f, y, 9.0f, 6.0f);
        }
        astar::Waypoints wp;
        bool ok = p.plan(20.0f, 60.0f, 160.0f, 60.0f, wp);
        check(ok, "walled arena: plan found");
        check(ok && pathClear(p, wp), "walled arena: path stays free");
        /* The route must actually cross x = 90 inside the gap band. */
        bool crosses_gap = false;
        for (uint8_t k = 1; ok && k < wp.n; k++) {
            if ((wp.x_cm[k - 1] - 90.0f) * (wp.x_cm[k] - 90.0f) <= 0.0f) {
                float t = (90.0f - wp.x_cm[k - 1]) / (wp.x_cm[k] - wp.x_cm[k - 1]);
                float y = wp.y_cm[k - 1] + t * (wp.y_cm[k] - wp.y_cm[k - 1]);
                if (y > 46.0f && y < 74.0f) {
                    crosses_gap = true;
                }
            }
        }
        check(crosses_gap, "walled arena: crosses through the gap");
    }

    /* 3. Sealed goal: no route must fail, not loop. */
    {
        Planner p;
        p.reset();
        p.blockArenaBorderCm(4.0f);
        p.blockRectCm(90.0f, 60.0f, 95.0f, 65.0f);   /* splits the arena */
        astar::Waypoints wp;
        check(!p.plan(20.0f, 60.0f, 160.0f, 60.0f, wp), "sealed arena: plan fails");
    }

    /* 4. Dynamic marking: after a ToF hit blocks the direct corridor, the
     * plan must change and still stay clear. */
    {
        Planner p;
        p.reset();
        p.blockArenaBorderCm(4.0f);
        astar::Waypoints wp1;
        bool ok1 = p.plan(90.0f, 10.0f, 90.0f, 110.0f, wp1);
        check(ok1 && wp1.n == 2, "dynamic: direct plan is a straight line");
        p.blockDiscCm(90.0f, 60.0f, 12.0f);
        astar::Waypoints wp2;
        bool ok2 = p.plan(90.0f, 10.0f, 90.0f, 110.0f, wp2);
        check(ok2 && pathClear(p, wp2), "dynamic: reroute around the disc");
        check(ok2 && wp2.n > 2, "dynamic: reroute has corners");
    }

    /* 5. extern "C" bridge: same behaviour through nav_bridge.h. */
    {
        nav_grid_reset();
        nav_waypoints_t wp;
        bool ok = nav_grid_plan_cm(20.0f, 20.0f, 160.0f, 100.0f, &wp);
        check(ok && wp.n >= 2, "bridge: plan found");
        check(nav_grid_ram_bytes() <= 36u * 1024u, "bridge: planner RAM within budget");
        /* Goal beyond the arena: clamped into the blocked border band, its
         * 3x3 free island stays unreachable, so no route. */
        check(!nav_grid_plan_cm(20.0f, 20.0f, 300.0f, 300.0f, &wp),
              "bridge: goal outside the arena fails");
    }

    /* 5b. The real replan: from everywhere along the golden path on the official
     * map, reach the end of that path (past the finish line, outside the grid)
     * without ever cutting through the middle of the U. */
    {
        const float ox = 0.1f * (float)g_path_origin_arena.x_mm, oy = 0.1f * (float)g_path_origin_arena.y_mm;
        const path_pt_t *end = &g_golden_path.pts[g_golden_path.n - 1];
        const float gx = 0.1f * (float)end->x_mm + ox, gy = 0.1f * (float)end->y_mm + oy;
        bool all_ok = true, shortcut = false, ends_right = true;

        for (int i = 0; i < g_golden_path.n; i += 3) {
            const float sx = 0.1f * (float)g_golden_path.pts[i].x_mm + ox;
            const float sy = 0.1f * (float)g_golden_path.pts[i].y_mm + oy;
            nav_grid_reset();
            for (int c = 0; c < g_static_cube_count; c++) {
                nav_grid_block_cube_cm(0.1f * (float)g_static_cubes[c].x_mm + ox,
                                       0.1f * (float)g_static_cubes[c].y_mm + oy);
            }
            nav_waypoints_t wp;
            if (!nav_grid_plan_cm(sx, sy, gx, gy, &wp)) {
                all_ok = false;
                std::printf("  no route from path point %d (%.1f, %.1f)\n", i, (double)sx, (double)sy);
                continue;
            }
            ends_right = ends_right && std::fabs(wp.x_cm[wp.n - 1] - gx) < 0.01f &&
                         std::fabs(wp.y_cm[wp.n - 1] - gy) < 0.01f;
            for (int k = 1; k < wp.n; k++) {
                for (int t = 0; t <= 100; t++) {
                    float x = wp.x_cm[k - 1] + 0.01f * (float)t * (wp.x_cm[k] - wp.x_cm[k - 1]);
                    float y = wp.y_cm[k - 1] + 0.01f * (float)t * (wp.y_cm[k] - wp.y_cm[k - 1]);
                    shortcut = shortcut || (x > 60.0f && x < 120.0f && y > 0.0f && y < 60.0f);
                }
            }
        }
        check(all_ok, "replan: a route from every point of the golden path");
        check(ends_right, "replan: every route ends at the end of the path");
        check(!shortcut, "replan: no route cuts through the middle of the U");

        /* A cube the map does not know, right ahead of the car in the left leg. */
        nav_grid_reset();
        for (int c = 0; c < g_static_cube_count; c++) {
            nav_grid_block_cube_cm(0.1f * (float)g_static_cubes[c].x_mm + ox,
                                   0.1f * (float)g_static_cubes[c].y_mm + oy);
        }
        nav_grid_mark_tof_cm(23.0f, 51.0f);
        nav_waypoints_t wp;
        check(nav_grid_plan_cm(16.9f, 40.0f, gx, gy, &wp), "replan: route around an unknown object");
    }

    /* 6. NaN input is rejected. */
    {
        Planner p;
        p.reset();
        astar::Waypoints wp;
        const float nan = std::sqrt(-1.0f);
        check(!p.plan(nan, 20.0f, 160.0f, 100.0f, wp), "NaN start rejected");
        check(!p.plan(20.0f, 20.0f, nan, 100.0f, wp), "NaN goal rejected");
    }

    /* 7. Planning must NOT permanently mutate occupancy around start/goal. */
    {
        Planner p;
        p.reset();
        p.blockDiscCm(50.0f, 50.0f, 8.0f);
        int ix = (int)((50.0f - kX0Cm) / kCellCm);
        int iy = (int)((50.0f - kY0Cm) / kCellCm);
        check(p.blockedCellPublic(ix, iy), "non-mutating: disc centre starts blocked");
        astar::Waypoints wp;
        (void)p.plan(50.0f, 50.0f, 160.0f, 100.0f, wp);
        check(p.blockedCellPublic(ix, iy), "non-mutating: disc centre remains blocked after plan()");
    }

    /* 8. Multi-goal O4/O5 finish band + cube-centre marking across 15 hard O4/O5 cases
     * (including official C3/C4 and real-floor inner-corridor blocks (125,10), (128,50), (125,65)). */
    {
        const float ox = 0.1f * (float)g_path_origin_arena.x_mm;
        const float oy = 0.1f * (float)g_path_origin_arena.y_mm;
        auto ptRect = [](float px, float py, float x0, float y0, float x1, float y1) {
            float dx = px < x0 ? x0 - px : (px > x1 ? px - x1 : 0.0f);
            float dy = py < y0 ? y0 - py : (py > y1 ? py - y1 : 0.0f);
            return std::sqrt(dx * dx + dy * dy);
        };
        auto bodyClrCube = [&](float ax, float ay, float cx, float cy) {
            return ptRect(ax, ay, cx - 5.0f, cy - 5.0f, cx + 5.0f, cy + 5.0f) - 4.1f;
        };
        struct Case { float bx, by, sx, sy; };
        const Case cases[] = {
            { 125.0f, 20.0f, 128.5f, 45.0f }, { 125.0f, 20.0f, 128.5f, 36.0f },
            { 135.0f, 15.0f, 128.5f, 40.0f }, { 135.0f, 15.0f, 128.5f, 31.0f },
            { 125.0f, 10.0f, 128.5f, 35.0f }, { 125.0f, 10.0f, 128.5f, 26.0f },
            { 130.0f, 30.0f, 128.5f, 55.0f }, { 130.0f, 35.0f, 128.5f, 60.0f },
            { 130.0f, 35.0f, 128.5f, 51.0f }, { 130.0f, 40.0f, 128.5f, 65.0f },
            { 130.0f, 45.0f, 128.5f, 70.0f }, { 128.0f, 50.0f, 128.5f, 75.0f },
            { 128.0f, 50.0f, 128.5f, 66.0f }, { 128.0f, 60.0f, 128.5f, 74.0f },
            { 125.0f, 65.0f, 112.8f, 73.6f }, { 125.0f, 65.0f, 138.0f, 74.0f },
        };
        int clean = 0;
        const int n_cases = (int)(sizeof(cases) / sizeof(cases[0]));
        for (int i = 0; i < n_cases; i++) {
            nav_grid_reset();
            for (int c = 0; c < g_static_cube_count; c++) {
                nav_grid_block_cube_cm(0.1f * (float)g_static_cubes[c].x_mm + ox,
                                       0.1f * (float)g_static_cubes[c].y_mm + oy);
            }
            nav_grid_mark_random_cm(cases[i].bx, cases[i].by);
            check(nav_grid_explains_random_cm(cases[i].bx, cases[i].by + 5.0f),
                  "random cube explains its own front face hit");
            nav_waypoints_t wp;
            bool ok = nav_grid_plan_finish_cm(cases[i].sx, cases[i].sy, -12.0f, &wp);
            float min_st = 1e9f, min_rd = 1e9f;
            bool in_void = false;
            if (ok) {
                for (int seg = 0; seg + 1 < wp.n; seg++) {
                    float x0 = wp.x_cm[seg], y0 = wp.y_cm[seg];
                    float x1 = wp.x_cm[seg + 1], y1 = wp.y_cm[seg + 1];
                    int steps = (int)std::ceil(std::hypot(x1 - x0, y1 - y0) * 2.0f);
                    if (steps < 1) steps = 1;
                    for (int t = 0; t <= steps; t++) {
                        float f = (float)t / (float)steps;
                        float ax = x0 + f * (x1 - x0), ay = y0 + f * (y1 - y0);
                        for (int c = 0; c < g_static_cube_count; c++) {
                            float clr = bodyClrCube(ax, ay, 0.1f * (float)g_static_cubes[c].x_mm + ox,
                                                    0.1f * (float)g_static_cubes[c].y_mm + oy);
                            if (clr < min_st) min_st = clr;
                        }
                        if (ay > 0.0f) {
                            float rclr = bodyClrCube(ax, ay, cases[i].bx, cases[i].by);
                            if (rclr < min_rd) min_rd = rclr;
                        }
                        if (ax > 60.0f && ax < 120.0f && ay > 0.0f && ay < 60.0f) {
                            in_void = true;
                        }
                    }
                }
            }
            bool end_ok = ok && wp.y_cm[wp.n - 1] <= -10.0f &&
                          wp.x_cm[wp.n - 1] >= 124.0f && wp.x_cm[wp.n - 1] <= 176.0f;
            if (ok && end_ok && !in_void && min_st >= 0.0f && min_rd >= 0.0f) {
                clean++;
            } else {
                std::printf("  FAIL case %d (%.0f,%.0f) from (%.1f,%.1f): ok=%d end=%d void=%d st=%.2f rd=%.2f\n",
                            i, (double)cases[i].bx, (double)cases[i].by, (double)cases[i].sx, (double)cases[i].sy,
                            ok, end_ok, in_void, (double)min_st, (double)min_rd);
            }
        }
        check(clean == n_cases, "O4/O5 multi-goal finish A*: 16/16 hard cases clear of static & random cubes");
        check(nav_grid_ram_bytes() <= 36u * 1024u, "O4/O5 upgrade: planner RAM still within 36 KB budget");
        check(nav_grid_in_arena_cm(160.0f, 30.0f, 3.0f), "arena check: outer O5 lane is inside");
        check(!nav_grid_in_arena_cm(90.0f, 30.0f, 3.0f), "arena check: forbidden U-void is outside");
        check(!nav_grid_in_arena_cm(179.0f, 30.0f, 3.0f), "arena check: tape edge is outside with 3 cm margin");
    }

    if (g_fail == 0) {
        std::printf("\nALL PASS\n");
        return 0;
    }
    std::printf("\n%d FAILURES\n", g_fail);
    return 1;
}
