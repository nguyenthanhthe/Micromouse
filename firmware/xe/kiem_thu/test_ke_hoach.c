/* Test trên máy tính: Lượt 2 bằng bản đồ ToF + tìm đường (ke_hoach.c), 23/11/2026.
 *
 * Mô phỏng cả lượt với code thật của xe: dạy đường (lai_mau.c), bản đồ + tìm đường
 * (ke_hoach.c), làm mượt (lam_muot_dung) và Pure Pursuit (bam_duong_cap_nhat). Tia 4 ToF
 * lấy từ tia_tof_cham() (đúng chỗ gắn), đọc 30 lần/giây. Bánh trễ bậc một 60 ms. Lớp an
 * toàn: ToF trước < 25 mm hoặc chéo < 15 mm thì phanh và lùi 3 cm (như an_toan.c).
 *
 * Kịch bản: không vật; 1 vật; 2 vật liền nhau; 3-8 vật ngẫu nhiên; vật hiện ra bất ngờ;
 * xe đặt lệch điểm đầu; đường cong có vật; khe Lượt 1 bị bịt, phải đi khe còn lại (24/11);
 * đường chữ U trên sa bàn thi với hàng rào theo làn. Đạt khi: thân xe không bao giờ chạm
 * vật, không ra quá hàng rào (kh_ngoai_rao + KH_RAO_DUNG_CM), trên sa bàn thì thân xe luôn
 * trong làn, về tới điểm cuối (cách <= 3 cm). Bố trí không có đường qua thì xe phải dừng an
 * toàn (không chạm).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_ke_hoach
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "xe.h"

#define DT        0.01f
#define NUA_KHOI  5.0f
#define SO_KHOI_TOI_DA 24

static int s_dat, s_hong;
static double s_tg_tong, s_tg_max, s_tg_max_co, s_tg_max_khong;
static long s_so_tim;

#define KIEM(dk, ...)                                                   \
    do {                                                                \
        if (dk) {                                                       \
            s_dat++;                                                    \
        } else {                                                        \
            s_hong++;                                                   \
            printf("HỎNG dòng %d: ", __LINE__);                         \
            printf(__VA_ARGS__);                                        \
            printf("\n");                                               \
        }                                                               \
    } while (0)

typedef struct {
    float x, y;
    float hien_khi_y;   /* chỉ xuất hiện khi xe đi qua y này (vật bất ngờ); -1e9 = có từ đầu */
    bool cu;            /* vật có từ Lượt 1: ghi lên bản đồ là vật cũ (không KH_MOI) */
    float x1, y1;       /* chỗ vật này nằm lúc Lượt 1, trong hệ toạ độ xe (khác x, y khi Lượt 2 đặt xe lệch) */
} khoi_t;

static khoi_t s_khoi[SO_KHOI_TOI_DA];
static int s_so_khoi;
static float s_xe_y;

static bool s_chi_cu;   /* tia() chỉ thấy vật Lượt 1 (để biết Lượt 1 đã đọc gì ở đó) */

static bool khoi_co(int k)
{
    return s_chi_cu ? s_khoi[k].cu : s_xe_y >= s_khoi[k].hien_khi_y;
}

static uint16_t tia(float px, float py, float ux, float uy)
{
    float best = 1e9f;
    for (int k = 0; k < s_so_khoi; k++) {
        if (!khoi_co(k)) {
            continue;
        }
        float kx = s_chi_cu ? s_khoi[k].x1 : s_khoi[k].x, ky = s_chi_cu ? s_khoi[k].y1 : s_khoi[k].y;
        float lo[2] = { kx - NUA_KHOI, ky - NUA_KHOI };
        float hi[2] = { kx + NUA_KHOI, ky + NUA_KHOI };
        float p[2] = { px, py }, d[2] = { ux, uy }, t0 = 0.0f, t1 = 200.0f;
        bool trung = true;
        for (int a = 0; a < 2 && trung; a++) {
            if (fabsf(d[a]) < 1e-6f) {
                trung = p[a] >= lo[a] && p[a] <= hi[a];
                continue;
            }
            float ta = (lo[a] - p[a]) / d[a], tb = (hi[a] - p[a]) / d[a];
            if (ta > tb) {
                float tmp = ta;
                ta = tb;
                tb = tmp;
            }
            t0 = fmaxf(t0, ta);
            t1 = fminf(t1, tb);
            trung = t0 <= t1;
        }
        if (trung && t0 < best) {
            best = t0;
        }
    }
    return best < 120.0f ? (uint16_t)lroundf(best * 10.0f) : 8190U;
}

/* ToF thật nhìn theo hình nón ~25 độ: số đo là khoảng cách gần nhất trong cả nón (lấy 9 tia). */
static void doc_tof(const vi_tri_t *vt, uint16_t r[4])
{
    for (uint8_t i = 0; i < 4U; i++) {
        float ox, oy, hx, hy;
        tia_tof_cham(vt, i, 0U, &ox, &oy);
        tia_tof_cham(vt, i, 100U, &hx, &hy);
        float ux = (hx - ox) / 10.0f, uy = (hy - oy) / 10.0f;
        r[i] = 8190U;
        for (int k = -4; k <= 4; k++) {
            float a = 0.2182f * (float)k / 4.0f, ca = cosf(a), sa = sinf(a);
            uint16_t v = tia(ox, oy, ux * ca - uy * sa, ux * sa + uy * ca);
            r[i] = v < r[i] ? v : r[i];
        }
        /* ToF ngửa 25 độ (xe thật): khối 10 cm ra khỏi nón khi xa hơn ~30 cm ngang; trong 15 cm
         * tia giữa chạm mặt khối (xiên = ngang / cos 25), xa hơn thì mép dưới nón (cos 12,5).
         * Rồi đổi ra ngang như cam_bien.c (x cos 25). */
        if (r[i] < 8190U) {
            float x = 0.1f * (float)r[i];
            if (x > 30.0f) {
                r[i] = 8190U;
            } else {
                float xien = x <= 15.0f ? x / 0.906f : x / 0.976f;
                float ngang = xien * TOF_HE_SO_NGANG;        /* như cam_bien.c */
                if (ngang * 10.0f > (float)TOF_GAN_TIA_GIUA_MM) {
                    ngang = xien * TOF_HE_SO_NGANG_XA;
                }
                r[i] = (uint16_t)lroundf(ngang * 10.0f);
            }
        }
    }
}

/* Khoảng hở nhỏ nhất giữa thân xe (mũi 6,3, đuôi 3,0, nửa rộng 4,1) và các khối. */
static float cach_than(const vi_tri_t *vt)
{
    float best = 1e9f, c = cosf(vt->th), s = sinf(vt->th);
    for (int k = 0; k <= 30; k++) {
        float u = (float)k / 30.0f;
        float vien[4][2] = {
            { -3.0f + u * 9.3f, 4.1f }, { -3.0f + u * 9.3f, -4.1f }, { 6.3f, -4.1f + u * 8.2f }, { -3.0f, -4.1f + u * 8.2f },
        };
        for (int e = 0; e < 4; e++) {
            float px = vt->x + vien[e][0] * c - vien[e][1] * s, py = vt->y + vien[e][0] * s + vien[e][1] * c;
            for (int q = 0; q < s_so_khoi; q++) {
                if (!khoi_co(q)) {
                    continue;
                }
                float dx = fabsf(px - s_khoi[q].x) - NUA_KHOI, dy = fabsf(py - s_khoi[q].y) - NUA_KHOI;
                float d = (dx <= 0.0f && dy <= 0.0f) ? 0.0f : hypotf(fmaxf(dx, 0.0f), fmaxf(dy, 0.0f));
                best = fminf(best, d);
            }
        }
    }
    return best;
}

/* Dạy đường: thẳng 200 cm dọc +Y, hoặc cong: 70 cm thẳng, cung 90 độ bán kính 30 cm sang
 * phải (-X là trái khi đi +Y), rồi 80 cm thẳng theo +X. */
static float s_cuoi_x, s_cuoi_y;
static void day(bool cong)
{
    lai_mau_bat_dau();
    float x = 0.0f, y = 0.0f;
    for (int i = 0; i <= 700; i++) {
        y = 0.1f * (float)i;
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, y);
    }
    if (!cong) {
        for (int i = 701; i <= 2000; i++) {
            y = 0.1f * (float)i;
            lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
            lai_mau_nap_diem(0.0f, y);
        }
        x = 0.0f;
    } else {
        for (int i = 1; i <= 470; i++) {          /* cung 90 độ, R = 30: dài 47 cm */
            float a = (float)i / 470.0f * 1.5707963f;
            x = 30.0f - 30.0f * cosf(a);
            y = 70.0f + 30.0f * sinf(a);
            lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
            lai_mau_nap_diem(x, y);
        }
        float x0 = x;
        for (int i = 1; i <= 800; i++) {
            x = x0 + 0.1f * (float)i;
            lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
            lai_mau_nap_diem(x, y);
        }
    }
    lai_mau_dung();
    if (lai_mau_dung_duong() != NULL) {
        printf("dựng đường dạy lỗi\n");
    }
    s_cuoi_x = x;
    s_cuoi_y = y;
}

/* Đường dạy thay cho lai_mau_duong() (sân thi: golden path làm đường Lượt 1). */
static const duong_t *s_tp_ep;
/* Gốc sa bàn của điểm đầu đường dạy (cm). (0, 0) = sàn tập, không có làn. */
static float s_goc_x, s_goc_y;
/* Lượt 2 đặt xe lệch (dx, dy) so với Lượt 1: xe vẫn tưởng mình ở (0, 0), còn vật và làn thật
 * thì dời đi (-dx, -dy) trong hệ toạ độ của xe. */
static float s_lech_dx, s_lech_dy;

/* Thân xe có ra ngoài làn sa bàn không (khi đang thử trên sa bàn). */
static float cach_lan(const vi_tri_t *vt)
{
    float best = 1e9f, c = cosf(vt->th), s = sinf(vt->th);
    const float g[4][2] = { { 6.3f, 4.1f }, { 6.3f, -4.1f }, { -3.0f, 4.1f }, { -3.0f, -4.1f } };
    for (int e = 0; e < 4; e++) {
        float px = vt->x + g[e][0] * c - g[e][1] * s + s_goc_x + s_lech_dx;
        float py = vt->y + g[e][0] * s + g[e][1] * c + s_goc_y + s_lech_dy;
        best = fminf(best, kh_ho_lan_cm(px, py));
    }
    return best;
}

/* Đường chữ U trên sa bàn thi, xuất phát ở gốc công bố (19,5; -7): chân trái x = 19,5,
 * cua R = 15 sang phải, ngang y = 90, cua xuống, chân phải x = 150,5 tới y = -10. Toạ độ
 * đường = toạ độ sân - gốc. */
static void day_chu_u(void)
{
    float x = 0.0f, y = 0.0f;
    lai_mau_bat_dau();
    for (int i = 0; i <= 820; i++) {
        y = 0.1f * (float)i;
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, y);
    }
    for (int i = 1; i <= 236; i++) {
        float a = (float)i / 236.0f * 1.5707963f;
        x = 15.0f - 15.0f * cosf(a);
        y = 82.0f + 15.0f * sinf(a);
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(x, y);
    }
    for (int i = 1; i <= 1010; i++) {
        x = 15.0f + 0.1f * (float)i;
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(x, y);
    }
    for (int i = 1; i <= 236; i++) {
        float a = (float)i / 236.0f * 1.5707963f;
        x = 116.0f + 15.0f * sinf(a);
        y = 82.0f + 15.0f * cosf(a);
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(x, y);
    }
    for (int i = 1; i <= 850; i++) {
        y = 82.0f - 0.1f * (float)i;
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(x, y);
    }
    lai_mau_dung();
    if (lai_mau_dung_duong() != NULL) {
        printf("dựng đường chữ U lỗi\n");
    }
    s_cuoi_x = x;
    s_cuoi_y = y;
}

typedef struct {
    bool ve_dich, cham, ra_rao, ket, ra_lan;
    float lan_min;
    float t, ho_min, lech_max, cach_dich, x_min, y_min, th_min, v_min, w_min;
    int giai_min;
    unsigned so_lan_tim, so_phanh, so_khe, so_cam, so_thoat;
} ket_qua_chay_t;

static ban_do_kh_t s_bd;
static ket_qua_kh_t s_ra;
/* KH_VET=1: in diễn biến từng lượt (để dò lỗi), không ảnh hưởng kết quả. */
static bool s_vet;
static lam_muot_t s_muot;
static thoat_t s_th;

static ket_qua_chay_t chay_bt(float x0, float th0_lech, bool biet_truoc)
{
    ket_qua_chay_t kq = { 0 };
    const duong_t *tp = s_tp_ep != NULL ? s_tp_ep : lai_mau_duong();
    vi_tri_t vt = { x0, 0.0f, 1.5707963f + th0_lech };
    float v = 0.0f, w = 0.0f, s_xe = 0.0f, t_tim = -1.0f, cho = 0.0f, lui = 0.0f, da_lui = 0.0f;
    float s_tien = 0.0f, t_tien = 0.0f;               /* chỗ xa nhất đã tới trên đường dạy, lúc tới */
    float s_tien_that = 0.0f, t_tien_that = 0.0f;     /* như trên nhưng bộ thoát không đặt lại (trần tuyệt đối) */
    int phanh_lien = 0;
    bool da_cam = false;                               /* đã cấm trong lần bế tắc này */
    bool het_khe = false;                              /* lần bế tắc này lách khe đã từ chối: không lách lại */
    uint16_t r[4] = { 8190U, 8190U, 8190U, 8190U };
    bam_duong_t pp = { tp, 0.0f };
    bool tren_day = true, toi_dich_ke = false;
    bool da_lui_hep = false;                           /* như kh_buoc: đã lùi tìm đường rộng ở s_hep */
    float s_hep = -1e9f;

    kh_bat_dau(&s_bd, tp);
    if ((s_goc_x != 0.0f || s_goc_y != 0.0f) && kh_dat_rao(&s_bd, s_goc_x, s_goc_y) && s_tp_ep == &g_duong_chinh) {
        int nap = kh_nap_khoi_co_dinh(&s_bd);          /* như bat_dau_chay (chỉ sân thi có 17 khối này) */
        if (s_vet) {
            printf("      nạp %d khối cố định, %u ô vật, khớp dời %.1f,%.1f xoay %.2f\n", nap, (unsigned)s_bd.so_o_vat,
                   (double)s_bd.khop_dx_cm, (double)s_bd.khop_dy_cm, (double)s_bd.khop_goc_rad);
        }
    }
    kq.lan_min = 1e9f;
    kh_thoat_dat_lai(&s_th);
    if (biet_truoc) {                                  /* bản đồ đúng từ đầu (đường thẳng dọc +Y) */
        for (int q = 0; q < s_so_khoi; q++) {
            for (float a = -NUA_KHOI; a <= NUA_KHOI + 0.01f; a += 1.0f) {
                for (float c = -NUA_KHOI; c <= NUA_KHOI + 0.01f; c += 1.0f) {
                    kh_dat_vat(&s_bd, s_khoi[q].x + a, s_khoi[q].y + c, s_khoi[q].y + c);
                }
            }
        }
    }
    kq.ho_min = 1e9f;
    for (int b = 0; b < 12000; b++) {
        float t = (float)b * DT;
        s_xe_y = vt.y;
        if (b % 3 == 0) {
            doc_tof(&vt, r);
            for (uint8_t i = 0; i < 4U; i++) {
                /* Như khi_co_mau_tof: điểm chạm vào vật Lượt 1 là vật cũ (không KH_MOI). Mô hình bi
                 * quan: trên xe, số đo lệch Lượt 1 khi xe đi vòng bị coi là vật mới. */
                /* Như lai_mau_vat_la_phia_truoc: số đo khớp (+-60 mm) số đo Lượt 1 của cùng cảm
                 * biến ở đâu đó trong +-6 cm quanh chỗ này trên đường dạy thì là vật cũ. */
                bool moi = true;
                if (r[i] < 2000U) {
                    s_chi_cu = true;
                    for (int ds = -6; ds <= 6 && moi; ds += 2) {
                        float sc = s_xe + (float)ds;
                        sc = sc < 0.0f ? 0.0f : (sc > duong_chieu_dai_cm(tp) ? duong_chieu_dai_cm(tp) : sc);
                        vi_tri_t p1;
                        uint16_t r1[4];
                        duong_diem_tai(tp, sc, &p1.x, &p1.y);
                        p1.th = duong_huong_tai(tp, sc);
                        doc_tof(&p1, r1);
                        moi = !(r1[i] < 2000U && abs((int)r[i] - (int)r1[i]) <= 60);
                    }
                    s_chi_cu = false;
                }
                kh_nap_tof(&s_bd, &vt, i, r[i], s_xe, moi);
            }
        }
        float d_xe = kh_lech(&s_bd, vt.x, vt.y, s_xe, &s_xe);
        kq.lech_max = fmaxf(kq.lech_max, fabsf(d_xe));
        if (kh_ra_bien(&s_bd, &vt, s_xe, d_xe)) {
            kq.ra_rao = true;                          /* như buoc_chay: RECOVERY (fence) */
        }
        if (s_goc_x != 0.0f || s_goc_y != 0.0f) {
            kq.lan_min = fminf(kq.lan_min, cach_lan(&vt));
        }
        if (s_xe > s_tien + KH_TIEN_CM) {              /* có tiến: xoá đếm lùi và đếm chờ */
            s_tien = s_xe;
            t_tien = t;
            phanh_lien = 0;
            da_lui = 0.0f;
            cho = 0.0f;
            da_cam = false;
            het_khe = false;
        }
        if (s_th.pha != THOAT_KHONG) {
            t_tien = t;                                /* bộ thoát có giới hạn thời gian riêng */
        }
        if (s_xe > s_tien_that + KH_TIEN_CM) {
            s_tien_that = s_xe;
            t_tien_that = t;
        }
        if (t - t_tien > 0.001f * (float)KH_KHONG_TIEN_MS || t - t_tien_that > 0.001f * (float)KH_BE_TAC_TOI_DA_MS) {
            kq.ket = true;                             /* như buoc_chay: không tiến được thì dừng */
            break;
        }

        float vl = 0.0f, wl = 0.0f;
        if (lui > 0.0f) {                              /* lớp an toàn đang lùi */
            vl = fabsf(d_xe) < KH_LUI_RAO_CM ? -5.0f : 0.0f;
            lui -= 5.0f * DT;
        } else if (r[1] < 25U || r[2] < 25U || r[0] < 15U || r[3] < 15U) {
            kq.so_phanh++;
            if (kh_cam_truoc(&s_bd, &vt, s_xe)) {      /* như buoc_chay: phanh gấp = lối này không lọt */
                kq.so_cam++;
            }
            if (++phanh_lien > 3) {                    /* an_toan.c: thử lại có hạn rồi bỏ cuộc */
                kq.ket = true;
                break;
            }
            lui = 3.0f;
            vl = 0.0f;
        } else {
            bool dang_men = s_th.pha == THOAT_MEN || s_th.pha == THOAT_QUAY;
            if (!dang_men && ((s_bd.da_doi && t - t_tim >= 0.001f * (float)KH_CHU_KY_MIN_MS) ||
                              t - t_tim >= 0.001f * (float)KH_CHU_KY_MS || pp.duong == NULL)) {
                s_bd.da_doi = false;
                t_tim = t;
                kq.so_lan_tim++;
                struct timespec c0, c1;
                timespec_get(&c0, TIME_UTC);
                s_bd.cho_giu_hep = r[1] > KH_KHE_TRUOC_MM && r[2] > KH_KHE_TRUOC_MM && r[0] >= KH_KHE_CHEO_MIN_MM &&
                                   r[3] >= KH_KHE_CHEO_MIN_MM;   /* như kh_buoc */
                bool co = kh_tim(&s_bd, &vt, s_xe, &s_ra);
                timespec_get(&c1, TIME_UTC);
                double ms = 1000.0 * (double)(c1.tv_sec - c0.tv_sec) + 1e-6 * (double)(c1.tv_nsec - c0.tv_nsec);
                s_tg_tong += ms;
                s_tg_max = ms > s_tg_max ? ms : s_tg_max;
                if (co) {
                    s_tg_max_co = ms > s_tg_max_co ? ms : s_tg_max_co;
                } else {
                    s_tg_max_khong = ms > s_tg_max_khong ? ms : s_tg_max_khong;
                }
                s_so_tim++;
                if (s_vet && co != (pp.duong != NULL)) {
                    printf("      t=%5.2f (%5.1f,%5.1f) th=%4.0f s=%5.1f d=%5.1f tim=%d lop dang_thu=%d lech=%4.1f hep=%d n=%u ToF %u %u %u %u\n",
                           (double)t, (double)vt.x, (double)vt.y, (double)(vt.th * 57.3f), (double)s_xe, (double)d_xe, co,
                           s_ra.dang_thu, (double)s_ra.lech_max_cm, s_ra.hep, s_ra.n, r[0], r[1], r[2], r[3]);
                    printf("        pha=%d chi_lui=%d s_tien=%.1f t_tien=%.1f\n", s_th.pha, s_th.chi_lui, (double)s_tien,
                           (double)t_tien);
                }
                if (!co) {
                    pp.duong = NULL;
                } else if (s_ra.tren_duong_day) {
                    if (!tren_day || pp.duong == NULL) {
                        pp.duong = tp;
                        pp.s = s_xe < 0.0f ? 0.0f : s_xe;
                    }
                    tren_day = true;
                    toi_dich_ke = true;
                } else if (lam_muot_dung(&s_muot, s_ra.diem, s_ra.n, 20U, 6.0f, NULL, 0)) {
                    pp.duong = &s_muot.duong;
                    pp.s = 0.0f;
                    tren_day = false;
                    toi_dich_ke = s_ra.toi_dich;
                }
            }
            float hd = duong_huong_tai(tp, s_xe < 0.0f ? 0.0f : s_xe) - fmaxf(-0.5f, fminf(0.5f, 0.08f * d_xe));
            float e_huong = atan2f(sinf(hd - vt.th), cosf(hd - vt.th));
            /* Như kh_buoc: chỉ có đường "vừa đủ" thì lùi theo vệt tìm đường rộng hơn. */
            if (s_xe > s_hep + KH_LUI_TRUOC_QUA_CM) {
                da_lui_hep = false;
            }
            if (pp.duong != NULL && !tren_day && s_ra.hep && !da_lui_hep && s_th.pha == THOAT_KHONG && s_th.vet_n >= 2) {
                kh_lui_truoc_bat_dau(&s_th, s_xe);
                s_hep = s_xe;
                da_lui_hep = true;                     /* mỗi chỗ chỉ lùi một lần */
                kq.so_thoat++;
                if (s_vet) {
                    printf("      t=%5.2f (%5.1f,%5.1f) s=%5.1f LUI TRUOC (chỉ có đường hẹp)\n", (double)t, (double)vt.x, (double)vt.y, (double)s_xe);
                }
            }
            bool lui_truoc = s_th.pha == THOAT_LUI_VET && s_th.chi_lui;
            if (lui_truoc && pp.duong != NULL && !s_ra.hep) {
                s_th.pha = THOAT_KHONG;                /* có đường rộng hơn: đi đường đó */
                lui_truoc = false;
                if (s_vet) {
                    printf("      t=%5.2f (%5.1f,%5.1f) s=%5.1f thấy đường rộng sau khi lùi %.1f cm\n", (double)t, (double)vt.x, (double)vt.y,
                           (double)s_xe, (double)s_th.da_lui);
                }
            }
            if (lui_truoc) {
                if (kh_thoat_buoc(&s_th, &s_bd, &vt, s_xe, d_xe, r, DT, &vl, &wl) == THOAT_XONG) {
                    s_th.pha = THOAT_KHONG;
                    da_lui_hep = true;
                    t_tim = -1.0f;
                }
            } else if (pp.duong == NULL && s_ra.dang_thu) {
                vl = 0.0f;                             /* còn lớp nới để thử: đứng yên một nhịp */
                wl = 0.0f;
            } else if (pp.duong == NULL && !het_khe && kh_lach_khe(r, e_huong, kh_gan_bien(&s_bd, &vt, s_xe, d_xe, KH_KHE_RAO_CM), &vl, &wl)) {
                if (s_vet && kq.so_khe % 100 == 0) {
                    printf("      t=%5.2f (%5.1f,%5.1f) lach khe ToF %u %u %u %u\n", (double)t, (double)vt.x, (double)vt.y, r[0], r[1], r[2], r[3]);
                }
                kq.so_khe++;                           /* bản đồ bế tắc, phía trước trống: lách khe */
            } else if (pp.duong == NULL && !da_cam && kh_cam_truoc(&s_bd, &vt, s_xe)) {
                da_cam = true;                         /* khe không lọt: cấm chỗ đó, tìm lối khác */
                het_khe = true;
                kq.so_cam++;
                t_tim = -1.0f;
            } else if (pp.duong == NULL) {
                het_khe = true;
                /* Không có đường: thoát kiểu Bug2 (như kh_buoc): lùi theo vệt, men vật, đổi phía. */
                if (s_th.pha == THOAT_KHONG) {
                    kh_thoat_bat_dau(&s_th, s_xe, r);
                    kq.so_thoat++;
                }
                pha_thoat_t ph_cu = s_th.pha;
                pha_thoat_t ph = kh_thoat_buoc(&s_th, &s_bd, &vt, s_xe, d_xe, r, DT, &vl, &wl);
                if (s_vet && ph != ph_cu) {
                    printf("      t=%5.2f (%5.1f,%5.1f) th=%4.0f s=%5.1f d=%5.1f THOAT %d -> %d tuong=%d ToF %u %u %u %u\n", (double)t,
                           (double)vt.x, (double)vt.y, (double)(vt.th * 57.3f), (double)s_xe, (double)d_xe, ph_cu, ph,
                           s_th.tuong, r[0], r[1], r[2], r[3]);
                    printf("        lui_duoc=%d vet_n=%d da_lui=%.1f\n", kh_lui_duoc(&s_bd, &vt, s_xe), s_th.vet_n,
                           (double)s_th.da_lui);
                    if (getenv("KH_VET_MAP") != NULL) {         /* bản đồ quanh chỗ bế tắc: # vật, x cấm, . đã xem */
                        for (int rr = 46; rr >= 28; rr--) {
                            printf("        s=%3d ", rr * 2);
                            for (int cc = KH_SO_COT - 1; cc >= 0; cc--) {
                                uint8_t o = s_bd.o[rr][cc];
                                putchar((o & KH_CAM) ? 'x' : ((o & KH_LA_VAT) ? '#' : ((o & KH_DA_XEM) ? '.' : ' ')));
                            }
                            printf("  rao %d/%d\n", s_bd.rao_trai[rr], s_bd.rao_phai[rr]);
                        }
                    }
                }
                if (ph == THOAT_XONG) {
                    s_th.pha = THOAT_KHONG;            /* gặp lại đường dạy: bám nó, tìm lại ngay */
                    pp.duong = tp;
                    pp.s = s_xe;
                    tren_day = true;
                    toi_dich_ke = true;
                    t_tim = -1.0f;
                } else if (ph == THOAT_HET) {
                    kq.ket = true;
                    break;
                }
                (void)da_lui;
                (void)cho;
            } else {
                if (s_th.pha == THOAT_LUI_VET) {
                    s_th.pha = THOAT_KHONG;            /* đang lùi mà tìm được đường: đi đường đó */
                }
                bam_duong_ra_t ra;
                bam_duong_cap_nhat(&pp, &vt, 7.5f, v, &ra);
                if (ra.xong) {
                    if (toi_dich_ke) {
                        kq.ve_dich = true;
                        break;
                    }
                    t_tim = -1.0f;                     /* hết đường kế hoạch: tìm lại ngay */
                }
                vl = tren_day ? 10.0f : (s_ra.hep ? KH_V_HEP_CMS : (s_ra.bo_gia_dinh ? KH_V_NOI_CMS : KH_V_NE_CMS));
                if (fabsf(ra.sai_huong) > XOAY_SAI_HUONG_RAD) {
                    vl = 0.0f;
                    wl = ra.sai_huong > 0.0f ? 2.5f : -2.5f;
                } else {
                    wl = vl * ra.do_cong;
                    wl = wl > 3.0f ? 3.0f : (wl < -3.0f ? -3.0f : wl);
                }
            }
        }
        if (s_th.pha == THOAT_KHONG && vl > 0.5f) {
            kh_vet_ghi(&s_th, vt.x, vt.y);
        }
        v += (vl - v) * DT / 0.06f;
        w += (wl - w) * DT / 0.06f;
        vt.x += v * cosf(vt.th) * DT;
        vt.y += v * sinf(vt.th) * DT;
        vt.th += w * DT;
        float ho = cach_than(&vt);
        if (ho < kq.ho_min) {
            kq.ho_min = ho;
            kq.x_min = vt.x;
            kq.y_min = vt.y;
            kq.th_min = vt.th;
            kq.v_min = vl;
            kq.w_min = wl;
            kq.giai_min = lui > 0.0f ? 1 : (pp.duong == NULL ? 2 : (tren_day ? 3 : 4));
        }
        kq.t = t;
    }
    kq.cham = kq.ho_min <= 0.0f;
    kq.ra_lan = kq.lan_min < 0.0f;
    kq.cach_dich = hypotf(vt.x - s_cuoi_x, vt.y - s_cuoi_y);
    return kq;
}

static ket_qua_chay_t chay(float x0, float th0_lech)
{
    return chay_bt(x0, th0_lech, false);
}

static void bao(const char *ten, ket_qua_chay_t kq, bool phai_ve)
{
    bool dat = !kq.cham && !kq.ra_rao && !kq.ra_lan && (phai_ve ? (kq.ve_dich && kq.cach_dich <= 3.0f) : (kq.ve_dich || kq.ket));
    printf("%-44s %s t=%5.1fs cách vật ít nhất %5.1f cm, lệch tối đa %4.1f cm, cách đích %4.1f cm, "
           "tìm %u lần, phanh %u, cấm %u, thoát %u",
           ten, kq.ve_dich ? "VỀ ĐÍCH" : (kq.ket ? "KẸT    " : "HẾT GIỜ"), (double)kq.t, (double)kq.ho_min,
           (double)kq.lech_max, (double)kq.cach_dich, kq.so_lan_tim, kq.so_phanh, kq.so_cam, kq.so_thoat);
    if (kq.lan_min < 1e8f) {
        printf(", cách mép làn ít nhất %4.1f cm", (double)kq.lan_min);
    }
    printf("%s\n", dat ? "" : "  <-- HỎNG");
    if (kq.ho_min < 1.0f) {
        printf("    sát nhất ở (%.1f, %.1f) hướng %.0f độ, lệnh v %.1f w %.2f, lúc %s\n", (double)kq.x_min, (double)kq.y_min,
               (double)(kq.th_min * 57.3f), (double)kq.v_min, (double)kq.w_min,
               kq.giai_min == 1 ? "an toàn lùi" : (kq.giai_min == 2 ? "không có đường" : (kq.giai_min == 3 ? "bám đường dạy" : "bám đường kế hoạch")));
        for (int q = 0; q < s_so_khoi; q++) {
            printf("    khối (%.1f, %.1f)\n", (double)s_khoi[q].x, (double)s_khoi[q].y);
        }
    }
    KIEM(!kq.cham, "%s: thân xe chạm vật", ten);
    KIEM(!kq.ra_rao, "%s: ra quá hàng rào (lệch %.1f cm)", ten, (double)kq.lech_max);
    KIEM(!kq.ra_lan, "%s: thân xe ra ngoài làn sa bàn (%.1f cm)", ten, (double)kq.lan_min);
    if (phai_ve) {
        KIEM(kq.ve_dich, "%s: không về đích", ten);
        KIEM(kq.cach_dich <= 3.0f, "%s: dừng cách điểm cuối %.1f cm", ten, (double)kq.cach_dich);
    } else {
        KIEM(kq.ve_dich || kq.ket, "%s: không về đích mà cũng không dừng an toàn", ten);
    }
}

static void dat_khoi(int n, const float *xy)
{
    s_so_khoi = n;
    for (int k = 0; k < n; k++) {
        s_khoi[k].x = xy[2 * k];
        s_khoi[k].y = xy[2 * k + 1];
        s_khoi[k].x1 = s_khoi[k].x;
        s_khoi[k].y1 = s_khoi[k].y;
        s_khoi[k].hien_khi_y = -1e9f;
        s_khoi[k].cu = false;
    }
}

static uint32_t s_lcg = 12345U;
static float ngau_nhien(float lo, float hi)
{
    s_lcg = s_lcg * 1664525U + 1013904223U;
    return lo + (hi - lo) * (float)(s_lcg >> 8) / 16777216.0f;
}

/* Sân thi chính thức: 17 khối cố định (vật Lượt 1), golden path làm đường Lượt 1, hàng rào
 * theo làn. Khối ngẫu nhiên (vật mới) đặt lần lượt ở mọi chỗ trên lưới 5 cm trong vùng x sân
 * 100..175, y 5..115 (Ô 3 phải, Ô 4, Ô 5) không đè khối khác, không vào ô cấm. Đếm: về đích,
 * dừng an toàn, chạm vật, ra khỏi làn. in_tung = in từng vị trí. */
static void san_thi(bool in_tung, int *ve, int *dung, int *cham, int *ra, int *tong)
{
    const float gx = 0.1f * (float)g_goc_duong_tren_san.x_mm, gy = 0.1f * (float)g_goc_duong_tren_san.y_mm;
    float px, py;

    s_tp_ep = &g_duong_chinh;
    duong_diem_tai(&g_duong_chinh, duong_chieu_dai_cm(&g_duong_chinh), &px, &py);
    s_cuoi_x = px;
    s_cuoi_y = py;
    s_goc_x = gx;
    s_goc_y = gy;
    *ve = *dung = *cham = *ra = *tong = 0;
    for (int lan = -1; lan < 400; lan++) {
        float ax = 0.0f, ay = 0.0f;
        if (lan >= 0) {                                 /* lan = -1: không có khối ngẫu nhiên */
            ax = 100.0f + 5.0f * (float)(lan % 16);
            ay = 5.0f + 5.0f * (float)(lan / 16);
            if (ay > 115.0f) {
                break;
            }
            if (ax - 5.0f < 0.0f || ax + 5.0f > 180.0f || ay + 5.0f > 120.0f ||
                (ax + 5.0f > 60.0f && ax - 5.0f < 120.0f && ay - 5.0f < 60.0f)) {
                continue;                               /* ra ngoài làn / vào ô cấm */
            }
            bool de = false;
            for (uint8_t k = 0; k < g_so_khoi_co_dinh; k++) {
                float kx = 0.1f * (float)g_khoi_co_dinh[k].x_mm + gx, ky = 0.1f * (float)g_khoi_co_dinh[k].y_mm + gy;
                de = de || (fabsf(kx - ax) < 10.0f && fabsf(ky - ay) < 10.0f);
            }
            if (de) {
                continue;
            }
        }
        const char *chon = getenv("KH_SAN_THI_XY");    /* "x,y" sân: chỉ chạy vị trí này; "0,0": không khối */
        if (chon != NULL) {
            float cx = 0.0f, cy = 0.0f;
            (void)sscanf(chon, "%f,%f", &cx, &cy);
            if (fabsf(cx - ax) > 0.1f || fabsf(cy - ay) > 0.1f) {
                continue;
            }
        }
        s_so_khoi = 0;
        for (uint8_t k = 0; k < g_so_khoi_co_dinh; k++) {
            s_khoi[s_so_khoi].x = 0.1f * (float)g_khoi_co_dinh[k].x_mm;
            s_khoi[s_so_khoi].y = 0.1f * (float)g_khoi_co_dinh[k].y_mm;
            s_khoi[s_so_khoi].hien_khi_y = -1e9f;
            s_khoi[s_so_khoi].cu = true;
            s_so_khoi++;
        }
        if (lan >= 0) {
            s_khoi[s_so_khoi].x = ax - gx;
            s_khoi[s_so_khoi].y = ay - gy;
            s_khoi[s_so_khoi].hien_khi_y = -1e9f;
            s_khoi[s_so_khoi].cu = false;
            s_so_khoi++;
        }
        /* KH_SAN_THI_LECH="dx,dy": Lượt 2 đặt xe lệch (cm) so với Lượt 1, xe không biết. */
        s_lech_dx = s_lech_dy = 0.0f;
        const char *lech = getenv("KH_SAN_THI_LECH");
        if (lech != NULL) {
            (void)sscanf(lech, "%f,%f", &s_lech_dx, &s_lech_dy);
        }
        for (int q = 0; q < s_so_khoi; q++) {
            s_khoi[q].x1 = s_khoi[q].x;
            s_khoi[q].y1 = s_khoi[q].y;
            s_khoi[q].x -= s_lech_dx;
            s_khoi[q].y -= s_lech_dy;
        }
        ket_qua_chay_t kq = chay(0.0f, 0.0f);
        s_lech_dx = s_lech_dy = 0.0f;
        char ten[64];
        snprintf(ten, sizeof ten, lan < 0 ? "sân thi, không khối ngẫu nhiên" : "sân thi, khối ngẫu nhiên (%3.0f,%3.0f)",
                 (double)ax, (double)ay);
        if (in_tung || kq.cham || kq.ra_lan || kq.ra_rao || !(kq.ve_dich || kq.ket)) {
            bao(ten, kq, lan < 0);
        } else {
            KIEM(true, "%s", ten);
        }
        if (lan < 0) {
            continue;
        }
        (*tong)++;
        *ve += kq.ve_dich ? 1 : 0;
        *dung += (!kq.ve_dich && kq.ket) ? 1 : 0;
        *cham += kq.cham ? 1 : 0;
        *ra += (kq.ra_lan || kq.ra_rao) ? 1 : 0;
    }
    s_tp_ep = NULL;
    s_goc_x = s_goc_y = 0.0f;
}

int main(void)
{
    char ten[64];
    int so_ket_that = 0, so_kha_thi = 0, so_ve = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (getenv("KH_SAN_THI") != NULL) {                 /* chỉ chạy sân thi, in từng vị trí */
        int ve, dung, cham, ra, tong;
        s_vet = getenv("KH_VET") != NULL;
        san_thi(true, &ve, &dung, &cham, &ra, &tong);
        printf("sân thi: %d vị trí khối ngẫu nhiên: về đích %d, dừng an toàn %d, chạm %d, ra khỏi làn %d\n", tong, ve, dung,
               cham, ra);
        return 0;
    }
    s_vet = getenv("KH_VET") != NULL;

    day(false);
    KIEM(lai_mau_duong() != NULL, "dạy đường thẳng thất bại");

    dat_khoi(0, NULL);
    bao("không vật", chay(0.0f, 0.0f), true);
    {
        const float a[] = { 0.0f, 60.0f };
        dat_khoi(1, a);
        bao("1 vật giữa đường", chay(0.0f, 0.0f), true);
    }
    for (int i = -8; i <= 8; i += 4) {
        const float a[] = { (float)i, 70.0f };
        dat_khoi(1, a);
        snprintf(ten, sizeof ten, "1 vật lệch %+d cm", i);
        bao(ten, chay(0.0f, 0.0f), true);
    }
    {
        const float a[] = { 0.0f, 60.0f, 0.0f, 100.0f };
        dat_khoi(2, a);
        bao("2 vật trên đường, cách 40 cm", chay(0.0f, 0.0f), true);
        const float b[] = { 0.0f, 60.0f, 0.0f, 85.0f };
        dat_khoi(2, b);
        bao("2 vật trên đường, cách 25 cm", chay(0.0f, 0.0f), true);
        const float c[] = { 2.0f, 60.0f, -12.0f, 80.0f };
        dat_khoi(2, c);
        /* ToF nón 25 độ: xe chưa phân biệt được lối vòng phải sát hàng rào, dừng an toàn. */
        bao("2 vật so le (chắn làn né trái)", chay(0.0f, 0.0f), false);
        const float d[] = { -3.0f, 60.0f, 11.0f, 82.0f };
        dat_khoi(2, d);
        bao("2 vật so le (chắn làn né phải)", chay(0.0f, 0.0f), true);
    }
    /* Khe quá hẹp (10,5 cm) ngay trên đường, nhưng có lối vòng bên phải (trong hàng rào); khối
     * phải hiện ra bất ngờ khi xe tới 55 cm: xe phải bỏ khe, tìm lối khác, không chạm. */
    {
        const float a[] = { -16.25f, 80.0f, 4.25f, 80.0f };
        dat_khoi(2, a);
        s_khoi[1].hien_khi_y = 55.0f;
        bao("khe 10,5 cm không lọt, có lối vòng (vật hiện bất ngờ)", chay(0.0f, 0.0f), true);
        const float b[] = { -4.25f, 80.0f, 16.25f, 80.0f };
        dat_khoi(2, b);
        /* Lối vòng trái chỉ dư ~1-2 cm ở sát hàng rào 16 cm, mà bản đồ ToF (nón 25 độ, ô 2 cm)
         * ghi khối trái to hơn thật ~2-3 cm: xe không thấy lối, phải dừng an toàn, không chạm.
         * (Bên phải xe thấy được vì 4 ToF gắn lệch về bên trái thân xe.) */
        bao("khe 10,5 cm không lọt, lối vòng trái quá sát rào (phải dừng)", chay(0.0f, 0.0f), false);
    }
    /* Khe hẹp giữa hai khối ngay trên đường dạy: mặt trong cách nhau g cm (xe rộng 8,2). */
    for (int g10 = 140; g10 >= 105; g10 -= 5) {
        float g = 0.1f * (float)g10, cx = 0.5f * g + NUA_KHOI;
        const float a[] = { -cx, 80.0f, cx, 80.0f };
        dat_khoi(2, a);
        snprintf(ten, sizeof ten, "khe hẹp %.1f cm giữa 2 khối%s", (double)g, g10 >= 120 ? "" : " (phải dừng)");
        /* Khe >= 12 cm (dư >= 1,9 cm mỗi bên) phải lách qua; hẹp hơn thì dừng, không chạm. */
        bao(ten, chay(0.0f, 0.0f), g10 >= 120);
    }
    {
        const float a[] = { 0.0f, 50.0f, 9.0f, 80.0f, -9.0f, 110.0f, 0.0f, 140.0f };
        dat_khoi(4, a);
        bao("4 vật zig-zag", chay(0.0f, 0.0f), true);
    }
    /* 3-8 vật ngẫu nhiên trên 40-180 cm, lệch -10..+10 cm. Có bố trí không có đường qua:
     * khi đó xe phải dừng an toàn. */
    for (int lan = 0; lan < 24; lan++) {
        int n = 3 + lan % 6;
        float xy[2 * SO_KHOI_TOI_DA];
        for (int k = 0; k < n; k++) {
            xy[2 * k] = ngau_nhien(-10.0f, 10.0f);
            xy[2 * k + 1] = 40.0f + (140.0f / (float)n) * ((float)k + ngau_nhien(0.0f, 0.6f));
        }
        dat_khoi(n, xy);
        snprintf(ten, sizeof ten, "%d vật ngẫu nhiên (lần %d)", n, lan + 1);
        ket_qua_chay_t kq = chay(0.0f, 0.0f);
        bool ket_that = false;
        if (!kq.ve_dich) {
            /* Kẹt: biết trước bản đồ thì có qua được không? Không qua được = bị chắn thật. */
            ket_qua_chay_t bt = chay_bt(0.0f, 0.0f, true);
            ket_that = !bt.ve_dich;
            printf("    (biết trước bản đồ: %s)\n", bt.ve_dich ? "QUA ĐƯỢC - xe đáng lẽ phải qua" : "cũng kẹt - bị chắn thật");
        }
        so_ket_that += ket_that ? 1 : 0;
        so_kha_thi += ket_that ? 0 : 1;
        so_ve += kq.ve_dich ? 1 : 0;
        bao(ten, kq, false);                           /* luôn: không chạm, không ra rào, về đích hoặc dừng an toàn */
    }
    {
        const float a[] = { 0.0f, 62.0f };
        dat_khoi(1, a);
        s_khoi[0].hien_khi_y = 40.0f;                  /* hiện ra khi xe tới 40 cm: cách mũi ~16 cm */
        bao("vật hiện ra bất ngờ trước mũi", chay(0.0f, 0.0f), true);
        const float b[] = { 0.0f, 60.0f, -7.0f, 90.0f };
        dat_khoi(2, b);
        s_khoi[1].hien_khi_y = 65.0f;                  /* vật thứ hai thả xuống lúc xe đang né */
        bao("vật thứ 2 thả xuống lúc đang né", chay(0.0f, 0.0f), true);
    }
    {
        const float a[] = { 0.0f, 70.0f };
        dat_khoi(1, a);
        bao("đặt lệch điểm đầu 3 cm, nghiêng 6 độ", chay(3.0f, 0.1f), true);
        dat_khoi(0, NULL);
        bao("đặt lệch điểm đầu -4 cm, không vật", chay(-4.0f, -0.08f), true);
    }
    {
        const float a[] = { -6.0f, 60.0f, -5.0f, 60.0f, 0.0f, 60.0f, 5.0f, 60.0f, 6.0f, 60.0f, 12.0f, 60.0f, -12.0f, 60.0f, 18.0f, 60.0f, -18.0f, 60.0f };
        dat_khoi(9, a);
        bao("tường kín ngang đường (phải dừng)", chay(0.0f, 0.0f), false);
    }

    /* Như sàn tập 24/11 (ảnh của Hưng, khối 10 cm): Lượt 1 đi qua khe A (11 cm) giữa hai khối,
     * Lượt 2 khe A bị bịt bằng một khối mới, phía kia khe A kín (khe 5,5 cm). Quét nhiều bố trí
     * của khe còn lại (khe B, nằm bên kia một khối, tâm lệch 20-26 cm): trái / phải, rộng 14-20
     * cm, khối bịt có từ đầu / hiện muộn, các khối xê dịch +-1 cm. Mọi khối trừ khối bịt là vật
     * Lượt 1, lọc như trên xe. Không lần nào được chạm hay ra rào; khe >= 16 cm phải về >= 60 %. */
    {
        int ve16 = 0, n16 = 0, ve14 = 0, n14 = 0;
        for (int ben = -1; ben <= 1; ben += 2) {
            for (int rong = 14; rong <= 20; rong += 2) {
                for (int muon = 0; muon <= 1; muon++) {
                    for (int xd = -1; xd <= 1; xd++) {
                        float g = (float)rong, lech = 0.5f * (float)xd;
                        /* khe A giữa 2 khối ±10,5; khối bịt ở giữa; khe B phía `ben`, phía kia kín */
                        float b[] = { -10.5f + lech, 80.0f, 10.5f - lech, 80.0f, 0.0f + lech, 80.0f + lech,
                                      (float)ben * (15.5f + g + 5.0f), 80.0f - lech, (float)(-ben) * 26.0f, 80.0f };
                        dat_khoi(5, b);
                        if (muon) {
                            s_khoi[2].hien_khi_y = 50.0f;
                        }
                        s_khoi[0].cu = s_khoi[1].cu = s_khoi[3].cu = s_khoi[4].cu = true;   /* chỉ khối bịt là mới */
                        ket_qua_chay_t kq = chay(0.0f, 0.0f);
                        snprintf(ten, sizeof ten, "quét: khe %s %d cm%s lệch %+.1f", ben < 0 ? "trái" : "phải", rong,
                                 muon ? " (bịt muộn)" : "", (double)lech);
                        bao(ten, kq, false);
                        if (rong >= 16) {
                            n16++;
                            ve16 += kq.ve_dich ? 1 : 0;
                        } else {
                            n14++;
                            ve14 += kq.ve_dich ? 1 : 0;
                        }
                    }
                }
            }
        }
        printf("quét khe bị bịt: khe 14 cm về đích %d / %d; khe 16-20 cm về đích %d / %d\n", ve14, n14, ve16, n16);
        /* 24/11 (KH_CP_SAT = 3, chọn cho sân thi: 0 chạm trên 267 vị trí khối ngẫu nhiên): 22 / 36. */
        KIEM(ve16 * 10 >= n16 * 6, "khe 16-20 cm chỉ về đích %d / %d (cần >= 60%%)", ve16, n16);
    }

    /* Sa bàn thi: hàng rào theo làn chữ U thay cho 22 cm quanh đường dạy. */
    {
        day_chu_u();
        KIEM(lai_mau_duong() != NULL, "dạy đường chữ U thất bại");
        kh_bat_dau(&s_bd, lai_mau_duong());
        bool khop = kh_dat_rao(&s_bd, 19.5f, -7.0f);
        KIEM(khop, "đường chữ U không khớp được làn sa bàn (cách mép %.1f cm)", (double)s_bd.khop_ho_cm);
        /* Chân trái, x = 19,5: bên trái (về x = 0) tâm xe tới được 19,5 - 4,1 - 3 = 12,4 cm (6
         * cột), bên phải (về ô cấm x = 60) 60 - 19,5 - 7,1 = 33,4 cm (16 cột). */
        KIEM(s_bd.rao_trai[20] == 6 && s_bd.rao_phai[20] == 16, "hàng rào chân trái: trái %d phải %d cột",
             s_bd.rao_trai[20], s_bd.rao_phai[20]);
        printf("khớp sa bàn: cách mép %.1f cm, dời %.0f,%.0f cm, xoay %.1f độ; hàng rào chân trái %d / %d cột\n",
               (double)s_bd.khop_ho_cm, (double)s_bd.khop_dx_cm, (double)s_bd.khop_dy_cm,
               (double)(s_bd.khop_goc_rad * 57.3f), s_bd.rao_trai[20], s_bd.rao_phai[20]);
        /* Đặt gốc sai 2 cm (đội đặt xe xê dịch): vẫn khớp, hàng rào gần như cũ. */
        khop = kh_dat_rao(&s_bd, 21.5f, -6.0f);
        KIEM(khop && s_bd.rao_trai[20] >= 5 && s_bd.rao_trai[20] <= 7, "gốc lệch 2 cm: khớp %d, trái %d cột", khop,
             s_bd.rao_trai[20]);

        s_goc_x = 19.5f;
        s_goc_y = -7.0f;
        dat_khoi(0, NULL);
        bao("sa bàn chữ U, không vật", chay(0.0f, 0.0f), true);
        /* Vật mới sát mép trái chân trái (x sân 14): bên trái không lọt (mép làn), phải vòng phải. */
        const float a[] = { -5.5f, 52.0f };
        dat_khoi(1, a);
        bao("sa bàn chữ U, vật sát mép làn, vòng phía trong", chay(0.0f, 0.0f), true);
        bao("sa bàn chữ U, như trên, đặt xe lệch 2 cm", chay(2.0f, 0.03f), true);
        /* Đoạn ngang trên: vật mới trên đường, phía ngoài (về mép y = 120) kín, lối còn lại ở phía trong làn. */
        const float b[] = { 50.0f, 95.0f, 50.0f, 107.0f, 50.0f, 117.0f };
        dat_khoi(3, b);
        bao("sa bàn chữ U, đoạn trên bị bịt, đi lối trong làn", chay(0.0f, 0.0f), true);
        s_goc_x = 0.0f;
        s_goc_y = 0.0f;

        /* Đường thẳng 200 cm từ cùng gốc vượt ra ngoài sa bàn: không khớp, dùng hàng rào đều. */
        day(false);
        kh_bat_dau(&s_bd, lai_mau_duong());
        KIEM(!kh_dat_rao(&s_bd, 19.5f, -7.0f) && s_bd.rao_trai[20] == (int)(KH_RAO_MAC_DINH_CM / KH_O_CM),
             "đường không nằm trong sa bàn mà vẫn khớp");
    }

    day(true);
    KIEM(lai_mau_duong() != NULL, "dạy đường cong thất bại");
    dat_khoi(0, NULL);
    bao("đường cong, không vật", chay(0.0f, 0.0f), true);
    {
        const float a[] = { 0.0f, 50.0f };
        dat_khoi(1, a);
        bao("đường cong, vật trước khúc cua", chay(0.0f, 0.0f), true);
        const float b[] = { 0.0f, 45.0f, 40.0f, 100.0f, 70.0f, 98.0f };
        dat_khoi(3, b);
        bao("đường cong, 3 vật (trước, sau khúc cua)", chay(0.0f, 0.0f), true);
    }

    /* Sân thi chính thức (24/11): khối ngẫu nhiên ở mọi chỗ của Ô 3 phải, Ô 4, Ô 5. Không lần nào
     * được chạm vật hay ra khỏi làn; về đích >= 95 % (24/11: 260 / 267, 7 lần dừng an toàn). */
    {
        int ve, dung, cham, ra, tong;
        san_thi(false, &ve, &dung, &cham, &ra, &tong);
        printf("sân thi: %d vị trí khối ngẫu nhiên: về đích %d, dừng an toàn %d, chạm %d, ra khỏi làn %d\n", tong, ve,
               dung, cham, ra);
        KIEM(cham == 0 && ra == 0, "sân thi: chạm %d, ra khỏi làn %d", cham, ra);
        KIEM(ve * 100 >= tong * 95, "sân thi: chỉ về đích %d / %d (cần >= 95%%)", ve, tong);
    }

    printf("bố trí ngẫu nhiên: %d bị chắn thật (dừng an toàn là đúng); %d / %d bố trí có đường qua thì về đích\n",
           so_ket_that, so_ve, so_kha_thi);
    KIEM(so_ve * 5 >= so_kha_thi * 4, "chỉ %d / %d bố trí có đường qua về được đích (cần >= 80%%)", so_ve, so_kha_thi);
    printf("  lâu nhất khi có đường %.2f ms, khi bế tắc (thử đủ các lớp) %.2f ms\n", s_tg_max_co, s_tg_max_khong);
    printf("thời gian kh_tim trên máy tính: trung bình %.3f ms, lâu nhất %.2f ms (%ld lần)\n", s_tg_tong / (double)s_so_tim, s_tg_max, s_so_tim);
    printf("test_ke_hoach: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
