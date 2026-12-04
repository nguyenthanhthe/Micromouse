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
 *   python firmware/xe/kiem_thu/chay_test.py host_sim   # build + chạy mặc định và matrix
 *   (file chạy nằm trong thư mục tạm, xem chay_test_may_tinh.py)
 *   host_sim                             # static map only
 *   host_sim matrix                # 12-case hardware/map/software test matrix
 *   host_sim 0 0 135 65            # plus an unannounced cube at arena (135, 65) cm
 *   host_sim 0.5 1.5               # car put down 0.5 cm to the right and 1.5 deg off
 *
 * The run logic below mirrors buoc_chay() in xe/may_trang_thai.c; keep them in step.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xe.h"

#define DT           0.01f
#define TOF_PERIOD   3          /* steps between samples of one sensor (30 ms) */
#define TOF_RANGE_CM 120.0f
#define MAX_CUBES    32

static const float k_mx[SO_TOF] = TOF_GAN_X_CM, k_my[SO_TOF] = TOF_GAN_Y_CM, k_ma[SO_TOF] = TOF_GOC_GAN_RAD;
static const uint16_t k_dung_mm[SO_TOF] = TOF_DUNG_MM;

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


/* ---- corridor scenario (argv[1] == "wall") --------------------------------
 * Straight run along a cell centre between two walls one cell (16.8 cm)
 * apart, with the odometry drifting sideways at 0.25 cm/s - what a 0.5 deg
 * heading bias or a wheel-diameter mismatch does to dead reckoning. Reports
 * the true cross-track error with wall re-localization off and on: without
 * it the drift integrates into the tracking error, with it the ToF nudge
 * cancels the drift down to gain/mount tolerance. */

static void corridor_beam(float px, float py, float th, uint8_t cam_bien, float wall_x, uint16_t *d_mm)
{
    (void)py;                      /* the simulated walls span the whole leg */
    float c = cosf(th), s = sinf(th);
    float bx = px + c * k_mx[cam_bien] - s * k_my[cam_bien];
    float a = th + k_ma[cam_bien];
    float dx = cosf(a);

    *d_mm = TOF_NGOAI_TAM;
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
    static diem_duong_t c_pts[151];
    static uint8_t c_vmax[151];
    static const uint16_t c_ckpt[1] = { 0U };
    for (int i = 0; i < 151; i++) {
        c_pts[i].x_mm = 0;
        c_pts[i].y_mm = (int16_t)(20 * i);
        c_vmax[i] = 255U;
    }
    const duong_t duong = { c_pts, c_vmax, c_ckpt, 151U, 20U };
    const float wall_x = 8.4f;     /* walls one 16.8 cm cell apart */
    const float troi = 0.25f;     /* cm/s lateral odometry drift */

    bam_duong_t pp = { &duong, 0.0f };
    bam_duong_ra_t ra = { 0 };
    vi_tri_t truth = { 0.0f, 0.0f, XP_HUONG_RAD };
    vi_tri_t vi_tri = truth;
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, max_xte = 0.0f;
    int buoc;

    for (buoc = 0; buoc < 2000; buoc++) {
        tia_tof_t tia;

        corridor_beam(truth.x, truth.y, truth.th, TOF_CHEO_TRAI, -wall_x, &tia.d_trai_mm);
        corridor_beam(truth.x, truth.y, truth.th, TOF_CHEO_PHAI, wall_x, &tia.d_phai_mm);
        tia.omega_rads = w;

        if (realign_on) {
            (void)tof_canh_tuong_buoc(&tia, &vi_tri, DT);
        }

        float v_hien_tai = fabsf(v_cmd);
        float nhin_truoc = NHIN_TRUOC_TOI_THIEU_CM + NHIN_TRUOC_KV_S * v_hien_tai;
        if (nhin_truoc > NHIN_TRUOC_TOI_DA_CM) nhin_truoc = NHIN_TRUOC_TOI_DA_CM;
        if (nhin_truoc < NHIN_TRUOC_TOI_THIEU_CM) nhin_truoc = NHIN_TRUOC_TOI_THIEU_CM;
        bam_duong_cap_nhat(&pp, &vi_tri, nhin_truoc, v_cmd, &ra);
        if (ra.xong) break;

        float v_muc_tieu = ho_so_toc_do_gioi_han(pp.duong, ra.s, TOC_DO_CHAY_CMS, GIA_TOC_GIAM_CMS2, GIA_TOC_NGANG_TOI_DA_CMS2);
        v_cmd = ho_so_toc_do_tang_dan(v_cmd, v_muc_tieu, GIA_TOC_TANG_CMS2, GIA_TOC_GIAM_CMS2, DT);
        float wc = v_cmd * ra.do_cong;
        if (fabsf(wc) > OMEGA_TOI_DA_RADS) wc = wc > 0.0f ? OMEGA_TOI_DA_RADS : -OMEGA_TOI_DA_RADS;
        v += (v_cmd - v) * (DT / 0.05f);
        w += (wc - w) * (DT / 0.05f);
        truth.x += v * cosf(truth.th) * DT;
        truth.y += v * sinf(truth.th) * DT;
        truth.th = wrap(truth.th + w * DT);
        /* odometry dead-reckons the same motion plus the lateral encoder
         * bias (a slide along the car's left axis) */
        vi_tri.x += (v * cosf(vi_tri.th) - troi * sinf(vi_tri.th)) * DT;
        vi_tri.y += (v * sinf(vi_tri.th) + troi * cosf(vi_tri.th)) * DT;
        vi_tri.th = wrap(vi_tri.th + w * DT);
        if (fabsf(truth.x) > max_xte) max_xte = fabsf(truth.x);
    }
    printf("  realign %s: max XTE %.2f cm, end XTE %+.2f cm, end s %.0f cm\n",
           realign_on ? "ON " : "OFF", (double)max_xte, (double)truth.x, (double)ra.s);
}

/* Mirror of the Run-2 bypass in may_trang_thai.c (vong_phat_hien / vong_giai_thich):
 * three in-band forward returns in a row from one front sensor, landing on a
 * candidate spot, swap the tracker onto that spot's pre-computed branch. */
static uint8_t bp_streak[SO_TOF];
static int bp_k = -1;

static bool bp_explains(const vi_tri_t *vi_tri, int cam_bien, uint16_t mm)
{
    float hx, hy;
    if (bp_k < 0) return false;
    tia_tof_cham(vi_tri, (uint8_t)cam_bien, mm, &hx, &hy);
    float dx = 0.1f * g_vi_tri_boc_tham[bp_k].x_mm - hx, dy = 0.1f * g_vi_tri_boc_tham[bp_k].y_mm - hy;
    return dx * dx + dy * dy <= 100.0f;
}

static void bp_detect(bam_duong_t *pp, int cam_bien, uint16_t mm, const vi_tri_t *vi_tri, float t)
{
    if (bp_k >= 0 || pp->duong != &g_duong_chinh || (cam_bien != 1 && cam_bien != 2)) return;
    if (mm < 150U || mm > 250U || tia_tof_cham_khoi_co_dinh(vi_tri, (uint8_t)cam_bien, mm)) {
        bp_streak[cam_bien] = 0;
        return;
    }
    if (++bp_streak[cam_bien] < 3U) return;
    bp_streak[cam_bien] = 0;
    float hx, hy;
    tia_tof_cham(vi_tri, (uint8_t)cam_bien, mm, &hx, &hy);
    for (int k = 0; k < g_so_duong_vong; k++) {
        float dx = 0.1f * g_vi_tri_boc_tham[k].x_mm - hx, dy = 0.1f * g_vi_tri_boc_tham[k].y_mm - hy;
        if (dx * dx + dy * dy > 100.0f) continue;
        float kc, s = duong_chieu_xe(&g_duong_vong[k], vi_tri->x, vi_tri->y, 0.0f, duong_chieu_dai_cm(&g_duong_vong[k]), &kc);
        if (kc > 8.0f) return;
        pp->duong = &g_duong_vong[k];
        pp->s = s;
        bp_k = k;
        printf("BYPASS %d at t=%.1fs, join %.1f cm off the golden path\n", k, (double)t, (double)kc);
        return;
    }
}

int run_test_matrix(void);

int main(int so_tham_so, char **ds_tham_so)
{
    if (so_tham_so >= 2 && strcmp(ds_tham_so[1], "matrix") == 0) {
        return run_test_matrix();
    }
    if (so_tham_so >= 2 && strcmp(ds_tham_so[1], "wall") == 0) {
        printf("corridor: straight run, walls 16.8 cm apart, odometry drifts 0.25 cm/s\n");
        run_corridor(false);
        run_corridor(true);
        return 0;
    }

    cube_t cubes[MAX_CUBES];
    int n = 0;
    const float ox = 0.1f * g_goc_duong_tren_san.x_mm, oy = 0.1f * g_goc_duong_tren_san.y_mm;

    /* Placement error: the car believes it stands at (0, 0, 90 deg) but was
     * put down place_x cm to the right and place_th off. Seen from the car's
     * own frame that moves every cube the other way. */
    float place_x = so_tham_so >= 3 ? (float)atof(ds_tham_so[1]) : 0.0f;
    float place_th = so_tham_so >= 3 ? (float)atof(ds_tham_so[2]) * 0.0174533f : 0.0f;

    for (int i = 0; i < g_so_khoi_co_dinh; i++) cubes[n++] = (cube_t){ 0.1f * g_khoi_co_dinh[i].x_mm, 0.1f * g_khoi_co_dinh[i].y_mm };
    int n_static = n;
    if (so_tham_so == 5) cubes[n++] = (cube_t){ (float)atof(ds_tham_so[3]) - ox, (float)atof(ds_tham_so[4]) - oy };
    for (int i = 0; i < n; i++) {
        float x = cubes[i].x - place_x, y = cubes[i].y, c = cosf(-place_th), s = sinf(-place_th);
        cubes[i] = (cube_t){ c * x - s * y, s * x + c * y };
    }

    bam_duong_t pp = { &g_duong_chinh, 0.0f };
    bam_duong_ra_t ra = { 0 };
    vi_tri_t vi_tri = { 0.0f, 0.0f, XP_HUONG_RAD };      /* origin = the car at START */
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, max_xte = 0.0f, min_clear = 1e9f, t = 0.0f;
    float min_range[SO_TOF];
    uint16_t last_mm[SO_TOF];
    unsigned streak = 0, false_unknown = 0;
    bool halted = false;

    for (int k = 0; k < SO_TOF; k++) {
        min_range[k] = TOF_RANGE_CM;
        last_mm[k] = 0xFFFFU;
    }

    for (int buoc = 0; buoc < 12000 && !halted; buoc++, t += DT) {
        /* sensors: the nearest surface inside each cone */
        for (int k = 0; k < SO_TOF; k++) {
            if ((buoc + k) % TOF_PERIOD) continue;
            float c = cosf(vi_tri.th), s = sinf(vi_tri.th);
            float px = vi_tri.x + c * k_mx[k] - s * k_my[k], py = vi_tri.y + s * k_mx[k] + c * k_my[k];
            float tot_nhat = TOF_RANGE_CM;
            for (int f = -4; f <= 4; f++) {
                float ang = vi_tri.th + k_ma[k] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
                float dx = cosf(ang), dy = sinf(ang);
                for (int i = 0; i < n; i++) {
                    float r = ray_cube(px, py, dx, dy, cubes[i]);
                    if (r >= 0.0f && r < tot_nhat) tot_nhat = r;
                }
            }
            if (tot_nhat < min_range[k]) min_range[k] = tot_nhat;
            /* khi_co_mau_tof() + an_toan_cap_nhat_tof(): TOF_DUNG_SO_MAU close readings in a row */
            uint16_t mm = tot_nhat < TOF_RANGE_CM ? (uint16_t)(tot_nhat * 10.0f) : 0xFFFFU;
            last_mm[k] = mm;
            bool vat_la = mm < TOF_VAT_LA_DUNG_MM && !tia_tof_cham_khoi_co_dinh(&vi_tri, (uint8_t)k, mm) &&
                           !bp_explains(&vi_tri, k, mm);
            bp_detect(&pp, k, mm, &vi_tri, t);
            if (vat_la && n == n_static) false_unknown++;
            if (mm < k_dung_mm[k] || vat_la) {
                if (++streak >= TOF_DUNG_SO_MAU) halted = true;
            } else if (k == SO_TOF - 1) {
                streak = 0;
            }
        }

        /* wall re-localization, exactly as buoc_chay() wires it: only ranges
         * no static cube explains reach it (a cube is not a corridor wall),
         * so on the static map this stays inactive */
        tia_tof_t tia;
        tia.omega_rads = w;
        tia.d_trai_mm = last_mm[TOF_CHEO_TRAI];
        tia.d_phai_mm = last_mm[TOF_CHEO_PHAI];
        if (tia_tof_cham_khoi_co_dinh(&vi_tri, TOF_CHEO_TRAI, tia.d_trai_mm)) tia.d_trai_mm = TOF_NGOAI_TAM;
        if (tia_tof_cham_khoi_co_dinh(&vi_tri, TOF_CHEO_PHAI, tia.d_phai_mm)) tia.d_phai_mm = TOF_NGOAI_TAM;
        (void)tof_canh_tuong_buoc(&tia, &vi_tri, DT);

        float v_hien_tai = fabsf(v_cmd);
        float nhin_truoc = NHIN_TRUOC_TOI_THIEU_CM + NHIN_TRUOC_KV_S * v_hien_tai;
        if (nhin_truoc > NHIN_TRUOC_TOI_DA_CM) nhin_truoc = NHIN_TRUOC_TOI_DA_CM;
        if (nhin_truoc < NHIN_TRUOC_TOI_THIEU_CM) nhin_truoc = NHIN_TRUOC_TOI_THIEU_CM;
        bam_duong_cap_nhat(&pp, &vi_tri, nhin_truoc, v_cmd, &ra);
        if (ra.lech_ngang > max_xte) max_xte = ra.lech_ngang;
        for (int i = 0; i < n; i++) {
            float d = dist_cube(vi_tri.x, vi_tri.y, cubes[i]);
            if (d < min_clear) min_clear = d;
        }
        if (ra.xong) break;

        float v_muc_tieu = ho_so_toc_do_gioi_han(pp.duong, ra.s, TOC_DO_CHAY_CMS, GIA_TOC_GIAM_CMS2, GIA_TOC_NGANG_TOI_DA_CMS2);
        v_cmd = ho_so_toc_do_tang_dan(v_cmd, v_muc_tieu, GIA_TOC_TANG_CMS2, GIA_TOC_GIAM_CMS2, DT);
        float vc = v_cmd, wc;
        if (fabsf(ra.sai_huong) > XOAY_SAI_HUONG_RAD) {
            vc = v_cmd = 0.0f;
            wc = ra.sai_huong > 0.0f ? XOAY_OMEGA_RADS : -XOAY_OMEGA_RADS;
        } else {
            wc = vc * ra.do_cong;
            if (fabsf(wc) > OMEGA_TOI_DA_RADS) { wc = wc > 0.0f ? OMEGA_TOI_DA_RADS : -OMEGA_TOI_DA_RADS; vc = v_cmd = wc / ra.do_cong; }
        }

        /* plant: 50 ms first-order wheel response */
        v += (vc - v) * (DT / 0.05f);
        w += (wc - w) * (DT / 0.05f);
        vi_tri.x += v * cosf(vi_tri.th) * DT;
        vi_tri.y += v * sinf(vi_tri.th) * DT;
        vi_tri.th = wrap(vi_tri.th + w * DT);
    }

    printf("start (0,0) = arena (%.1f, %.1f) cm, path %.0f cm, %d static cube(s)%s\n", (double)ox, (double)oy,
           (double)duong_chieu_dai_cm(&g_duong_chinh), n_static, n > n_static ? " + 1 extra" : "");
    printf("%s  t=%.1fs  s=%.0fcm  end pose (%.1f, %.1f) cm  xte=%.1fcm  centre-to-cube=%.1fcm\n",
           halted ? "ToF HALT" : ra.xong ? "FINISHED" : "TIMEOUT", (double)t, (double)ra.s, (double)vi_tri.x, (double)vi_tri.y,
           (double)max_xte, (double)min_clear);
    if (halted) {
        /* Nose-to-cube gap left when the guard fires, and the room a GIA_TOC_GIAM_CMS2 stop needs. */
        float khe = 1e9f;
        for (int i = n_static; i < n; i++) khe = fminf(khe, dist_cube(vi_tri.x + 6.3f * cosf(vi_tri.th), vi_tri.y + 6.3f * sinf(vi_tri.th), cubes[i]));
        printf("  at the halt: v=%.0f cm/s, nose-to-cube %.1f cm, stopping distance %.1f cm\n", (double)v, (double)khe,
               (double)(v * v / (2.0f * GIA_TOC_GIAM_CMS2)));
    }
    printf("closest ToF return (mm) / halt threshold:");
    for (int k = 0; k < SO_TOF; k++) printf("  %d/%u", (int)(min_range[k] * 10.0f), k_dung_mm[k]);
    printf("   static returns taken for unknown: %u\n", false_unknown);

    /* Body half width is 4.1 cm: anything under that is a collision. */
    bool ok = n > n_static ? (halted || ra.xong) && min_clear >= 4.6f : ra.xong && !halted && min_clear >= 4.6f;
    printf("%s\n", ok ? "OK" : "FAIL");
    return ok ? 0 : 1;
}
