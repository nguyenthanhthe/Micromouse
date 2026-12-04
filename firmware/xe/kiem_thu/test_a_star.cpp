/* Host test for the A* grid planner (no hardware): builds arenas, plans,
 * and checks the path actually avoids the blocked cells and reaches the
 * goal. Mirrors tools/test_matrix.c in spirit.
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_a_star
 */
#include <cmath>
#include <cstdio>

#include "../tim_duong_astar.cpp"   /* bộ tìm đường A*, biên dịch chung với test */

extern "C" void chip_watchdog_cho_an(void) {}   /* trên máy tính không có watchdog */
extern "C" {
#include "xe.h"                         /* bảng đường chính và các khối */
}

using astar::kSanCaoCm;
using astar::kSanRongCm;
using astar::kOCm;
using astar::kLuoiNX;
using astar::kLuoiNY;
using astar::kX0Cm;
using astar::kY0Cm;
using astar::BoTimDuong;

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
static bool pathClear(const BoTimDuong &p, const astar::DsDiemDen &wp)
{
    for (uint8_t k = 1; k < wp.n; k++) {
        float x0 = wp.x_cm[k - 1], y0 = wp.y_cm[k - 1];
        float dx = wp.x_cm[k] - x0, dy = wp.y_cm[k] - y0;
        float kc = std::sqrt(dx * dx + dy * dy);
        int n = (int)(kc / 0.25f) + 1;
        for (int i = 0; i <= n; i++) {
            float t = (float)i / (float)n;
            float x = x0 + dx * t, y = y0 + dy * t;
            int ix = (int)((x - kX0Cm) / kOCm);
            int iy = (int)((y - kY0Cm) / kOCm);
            if (ix < 0 || ix >= kLuoiNX || iy < 0 || iy >= kLuoiNY) {
                return false;
            }
            if (p.oBiChanCongKhai(ix, iy)) {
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
        BoTimDuong p;
        p.dat_lai();
        astar::DsDiemDen wp;
        bool ok = p.tim_duong(20.0f, 20.0f, 160.0f, 100.0f, wp);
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
        BoTimDuong p;
        p.dat_lai();
        p.chanVienSanCm(4.0f);
        for (float y = 10.0f; y <= 110.0f; y += 12.0f) {
            if (y > 50.0f && y < 70.0f) {
                continue;                    /* the gap */
            }
            p.chanHinhChuNhatCm(90.0f, y, 9.0f, 6.0f);
        }
        astar::DsDiemDen wp;
        bool ok = p.tim_duong(20.0f, 60.0f, 160.0f, 60.0f, wp);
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
        BoTimDuong p;
        p.dat_lai();
        p.chanVienSanCm(4.0f);
        p.chanHinhChuNhatCm(90.0f, 60.0f, 95.0f, 65.0f);   /* splits the arena */
        astar::DsDiemDen wp;
        check(!p.tim_duong(20.0f, 60.0f, 160.0f, 60.0f, wp), "sealed arena: plan fails");
    }

    /* 4. Dynamic marking: after a ToF hit blocks the direct corridor, the
     * plan must change and still stay clear. */
    {
        BoTimDuong p;
        p.dat_lai();
        p.chanVienSanCm(4.0f);
        astar::DsDiemDen wp1;
        bool ok1 = p.tim_duong(90.0f, 10.0f, 90.0f, 110.0f, wp1);
        check(ok1 && wp1.n == 2, "dynamic: direct plan is a straight line");
        p.chanHinhTronCm(90.0f, 60.0f, 12.0f);
        astar::DsDiemDen wp2;
        bool ok2 = p.tim_duong(90.0f, 10.0f, 90.0f, 110.0f, wp2);
        check(ok2 && pathClear(p, wp2), "dynamic: reroute around the disc");
        check(ok2 && wp2.n > 2, "dynamic: reroute has corners");
    }

    /* 5. extern "C" bridge: same behaviour through nav_bridge.h. */
    {
        luoi_dat_lai();
        ds_diem_den_t wp;
        bool ok = luoi_tim_duong_cm(20.0f, 20.0f, 160.0f, 100.0f, &wp);
        check(ok && wp.n >= 2, "bridge: plan found");
        check(luoi_so_byte_ram() <= 36u * 1024u, "bridge: planner RAM within budget");
        /* Goal beyond the arena: clamped into the blocked border band, its
         * 3x3 free island stays unreachable, so no route. */
        check(!luoi_tim_duong_cm(20.0f, 20.0f, 300.0f, 300.0f, &wp),
              "bridge: goal outside the arena fails");
    }

    /* 5b. The real replan: from everywhere along the golden path on the official
     * map, reach the end of that path (past the finish line, outside the grid)
     * without ever cutting through the middle of the U. */
    {
        const float ox = 0.1f * (float)g_goc_duong_tren_san.x_mm, oy = 0.1f * (float)g_goc_duong_tren_san.y_mm;
        const diem_duong_t *end = &g_duong_chinh.diem[g_duong_chinh.n - 1];
        const float gx = 0.1f * (float)end->x_mm + ox, gy = 0.1f * (float)end->y_mm + oy;
        bool all_ok = true, shortcut = false, ends_right = true;

        for (int i = 0; i < g_duong_chinh.n; i += 3) {
            const float sx = 0.1f * (float)g_duong_chinh.diem[i].x_mm + ox;
            const float sy = 0.1f * (float)g_duong_chinh.diem[i].y_mm + oy;
            luoi_dat_lai();
            for (int c = 0; c < g_so_khoi_co_dinh; c++) {
                luoi_chan_khoi_cm(0.1f * (float)g_khoi_co_dinh[c].x_mm + ox,
                                       0.1f * (float)g_khoi_co_dinh[c].y_mm + oy);
            }
            ds_diem_den_t wp;
            if (!luoi_tim_duong_cm(sx, sy, gx, gy, &wp)) {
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
        luoi_dat_lai();
        for (int c = 0; c < g_so_khoi_co_dinh; c++) {
            luoi_chan_khoi_cm(0.1f * (float)g_khoi_co_dinh[c].x_mm + ox,
                                   0.1f * (float)g_khoi_co_dinh[c].y_mm + oy);
        }
        luoi_danh_dau_tof_cm(23.0f, 51.0f);
        ds_diem_den_t wp;
        check(luoi_tim_duong_cm(16.9f, 40.0f, gx, gy, &wp), "replan: route around an unknown object");
    }

    /* 6. NaN input is rejected. */
    {
        BoTimDuong p;
        p.dat_lai();
        astar::DsDiemDen wp;
        const float nan = std::sqrt(-1.0f);
        check(!p.tim_duong(nan, 20.0f, 160.0f, 100.0f, wp), "NaN start rejected");
        check(!p.tim_duong(20.0f, 20.0f, nan, 100.0f, wp), "NaN goal rejected");
    }

    /* 7. Multi-goal search must preserve occupancy grid (no permanent 3x3 hole punched by earlier goals). */
    {
        luoi_dat_lai();
        luoi_chan_khoi_noi_cm(145.0f, 15.0f, 7.0f);   /* T16 near finish */
        int gx = (int)((145.0f - kX0Cm) / kOCm), gy = (int)((10.0f - kY0Cm) / kOCm);
        bool truoc = g_luoi.oBiChanCongKhai(gx, gy);
        const float dx[3] = { 128.5f, 145.0f, 165.0f };
        const float dy[3] = { -16.0f, -16.0f, -16.0f };
        ds_diem_den_t wp;
        bool ok = luoi_tim_duong_nhieu_dich_cm(130.0f, 60.0f, dx, dy, 3U, &wp);
        bool sau = g_luoi.oBiChanCongKhai(gx, gy);
        check(ok && truoc && sau, "multi-goal: occupancy preserved and blocked goal not punched open");
    }

    if (g_fail == 0) {
        std::printf("\nALL PASS\n");
        return 0;
    }
    std::printf("\n%d FAILURES\n", g_fail);
    return 1;
}
