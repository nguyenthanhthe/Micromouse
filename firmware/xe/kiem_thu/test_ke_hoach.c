/* Test trên máy tính: Lượt 2 bằng bản đồ ToF + tìm đường (ke_hoach.c), 23/11/2026.
 *
 * Mô phỏng cả lượt với code thật của xe: dạy đường (lai_mau.c), bản đồ + tìm đường
 * (ke_hoach.c), làm mượt (lam_muot_dung) và Pure Pursuit (bam_duong_cap_nhat). Tia 4 ToF
 * lấy từ tia_tof_cham() (đúng chỗ gắn), đọc 30 lần/giây. Bánh trễ bậc một 60 ms. Lớp an
 * toàn: ToF trước < 25 mm hoặc chéo < 15 mm thì phanh và lùi 3 cm (như an_toan.c).
 *
 * Kịch bản: không vật; 1 vật; 2 vật liền nhau; 3-8 vật ngẫu nhiên; vật hiện ra bất ngờ;
 * xe đặt lệch điểm đầu; đường cong có vật. Đạt khi: thân xe không bao giờ chạm vật, không
 * ra quá hàng rào 18 cm, về tới điểm cuối (cách <= 3 cm). Bố trí không có đường qua thì
 * xe phải dừng an toàn (không chạm).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_ke_hoach
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "xe.h"

#define DT        0.01f
#define NUA_KHOI  5.0f
#define SO_KHOI_TOI_DA 10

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
} khoi_t;

static khoi_t s_khoi[SO_KHOI_TOI_DA];
static int s_so_khoi;
static float s_xe_y;

static bool khoi_co(int k)
{
    return s_xe_y >= s_khoi[k].hien_khi_y;
}

static uint16_t tia(float px, float py, float ux, float uy)
{
    float best = 1e9f;
    for (int k = 0; k < s_so_khoi; k++) {
        if (!khoi_co(k)) {
            continue;
        }
        float lo[2] = { s_khoi[k].x - NUA_KHOI, s_khoi[k].y - NUA_KHOI };
        float hi[2] = { s_khoi[k].x + NUA_KHOI, s_khoi[k].y + NUA_KHOI };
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
/* 4 tấm ToF (26/11): tâm header J3-J6 theo PCB (như TOF_GAN_*), module 25 x 10,7 mm ngả ra trước 25 độ
 * (chìa 0,45 cm). */
static const float k_tof_hdr[4][3] = { { 5.40f, 3.41f, 45.0f }, { 5.67f, 1.35f, 10.0f }, { 5.67f, -1.28f, -10.0f }, { 5.40f, -3.45f, -45.0f } };

static float cach_than(const vi_tri_t *vt)
{
    float best = 1e9f, c = cosf(vt->th), s = sinf(vt->th);
    for (int k = 0; k <= 30; k++) {
        float u = (float)k / 30.0f;
        float vien[4 + 16][2] = {
            { -3.0f + u * 9.3f, 4.1f }, { -3.0f + u * 9.3f, -4.1f }, { 6.3f, -4.1f + u * 8.2f }, { -3.0f, -4.1f + u * 8.2f },
        };
        for (int t = 0; t < 4; t++) {                 /* 4 cạnh mỗi tấm ToF */
            float a = k_tof_hdr[t][2] * 0.0174533f, fx = cosf(a), fy = sinf(a), ax = -fy, ay = fx;
            float m = -1.25f + 2.5f * u, l = 0.6f * u;    /* 30/11: tấm chìa 6 mm ngoài header (Hưng đo) */
            float h0x = k_tof_hdr[t][0], h0y = k_tof_hdr[t][1];
            vien[4 + 4 * t][0] = h0x + ax * m;          vien[4 + 4 * t][1] = h0y + ay * m;
            vien[5 + 4 * t][0] = h0x + ax * m + fx * 0.6f; vien[5 + 4 * t][1] = h0y + ay * m + fy * 0.6f;
            vien[6 + 4 * t][0] = h0x - ax * 1.25f + fx * l; vien[6 + 4 * t][1] = h0y - ay * 1.25f + fy * l;
            vien[7 + 4 * t][0] = h0x + ax * 1.25f + fx * l; vien[7 + 4 * t][1] = h0y + ay * 1.25f + fy * l;
        }
        for (int e = 0; e < 4 + 16; e++) {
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

typedef struct {
    bool ve_dich, cham, ra_rao, ket;
    float t, ho_min, lech_max, cach_dich, x_min, y_min, th_min, v_min, w_min;
    int giai_min;
    unsigned so_lan_tim, so_phanh, so_khe, so_cam, so_thoat, so_mu;
} ket_qua_chay_t;

/* 28/11: Lượt 2 phân loại vật cũ / mới bằng đúng hàm của xe (lai_mau_vat_la_phia_truoc), dựa
 * trên số đo ToF đã ghi lúc dạy (day_co_tof). false: mọi vật là vật mới (các kịch bản cũ). */
static bool s_phan_loai;
static ban_do_kh_t s_bd;
static ket_qua_kh_t s_ra;
static lam_muot_t s_muot;
static thoat_t s_th;

static ket_qua_chay_t chay_bt(float x0, float th0_lech, bool biet_truoc)
{
    ket_qua_chay_t kq = { 0 };
    const duong_t *tp = lai_mau_duong();
    vi_tri_t vt = { x0, 0.0f, 1.5707963f + th0_lech };
    float v = 0.0f, w = 0.0f, s_xe = 0.0f, t_tim = -1.0f, cho = 0.0f, lui = 0.0f, da_lui = 0.0f;
    float s_tien = 0.0f, t_tien = 0.0f;               /* chỗ xa nhất đã tới trên đường dạy, lúc tới */
    float s_tien_that = 0.0f, t_tien_that = 0.0f;     /* như trên, bộ thoát không đặt lại (trần tuyệt đối) */
    int phanh_lien = 0;
    bool da_cam = false;                               /* đã cấm trong lần bế tắc này */
    bool het_khe = false;                              /* lần bế tắc này lách khe đã từ chối: không lách lại */
    float mu_den = -1.0f;
    bool da_xoa_cam = false;                           /* như s_kh_da_xoa_cam */                              /* như s_kh_mu_den_s: bám đường dạy chậm tới đây */
    uint16_t r[4] = { 8190U, 8190U, 8190U, 8190U };
    bam_duong_t pp = { tp, 0.0f };
    bool tren_day = true, toi_dich_ke = false;

    kh_bat_dau(&s_bd, tp);
    if (s_phan_loai) {
        kh_nap_lan1(&s_bd, lai_mau_anh(), tp->n);      /* như bat_dau_chay: bản đồ Lượt 1 có sẵn */
    }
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
                static const uint8_t k_anh[4] = { 0U, LAI_MAU_TOF_TRUOC_TRAI, LAI_MAU_TOF_TRUOC_PHAI, 1U };
                bool moi = !s_phan_loai || (lai_mau_vat_la_phia_truoc(k_anh[i], s_xe, r[i]) &&
                                            (!s_bd.co_lan1 || kh_vat_moi(&s_bd, &vt, i, r[i], s_xe))) ||
                           (kh_tren_lan_than(&s_bd, &vt, i, r[i], s_xe) &&
                            lai_mau_khac_lan1(k_anh[i], s_xe, r[i], KH_LAN_THAN_GIONG_MM)) ||
                           (r[i] < KH_SAT_HON_MM && lai_mau_gan_hon_lan1(k_anh[i], s_xe, r[i], KH_SAT_HON_LAN1_MM));   /* như khi_co_mau_tof */
                kh_nap_tof(&s_bd, &vt, i, r[i], s_xe, moi);
            }
        }
        float d_xe = kh_lech(&s_bd, vt.x, vt.y, s_xe, &s_xe);
        kq.lech_max = fmaxf(kq.lech_max, fabsf(d_xe));
        if (s_xe > s_tien + KH_TIEN_CM) {              /* có tiến: xoá đếm lùi và đếm chờ */
            s_tien = s_xe;
            t_tien = t;
            phanh_lien = 0;
            da_lui = 0.0f;
            cho = 0.0f;
            da_cam = false;
            het_khe = false;
            da_xoa_cam = false;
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
            vl = fabsf(d_xe) < KH_LUI_RAO_CM ? -AT_LUI_CMS : 0.0f;   /* như an_toan.c: AT_LUI_CMS trong AT_LUI_MS */
            lui -= AT_LUI_CMS * DT;
        } else if (r[1] < 25U || r[2] < 25U || r[0] < 15U || r[3] < 15U) {
            kq.so_phanh++;
            if (s_th.pha == THOAT_KHONG && s_xe >= mu_den && kh_cam_truoc(&s_bd, &vt, s_xe)) {   /* như buoc_chay: đang lùi thì không cấm */
                kq.so_cam++;
                het_khe = true;                        /* như buoc_chay: không lách lại, lùi theo vệt, tìm lại */
                pp.duong = NULL;
                t_tim = -1.0f;
                kh_thoat_bat_dau(&s_th, s_xe, r);
            }
            if (++phanh_lien > 3) {                    /* an_toan.c: thử lại có hạn rồi bỏ cuộc */
                kq.ket = true;
                break;
            }
            lui = AT_LUI_CMS * 0.001f * (float)AT_LUI_MS;   /* ~1 cm như xe thật (trước đây mô phỏng lùi mù 3 cm) */
            vl = 0.0f;
        } else {
            bool dang_men = s_th.pha == THOAT_MEN || s_th.pha == THOAT_QUAY;
            if (!dang_men && s_xe >= mu_den && ((s_bd.da_doi && t - t_tim >= 0.001f * (float)KH_CHU_KY_MIN_MS) ||
                              t - t_tim >= 0.001f * (float)KH_CHU_KY_MS || pp.duong == NULL)) {
                s_bd.da_doi = false;
                t_tim = t;
                kq.so_lan_tim++;
                struct timespec c0, c1;
                timespec_get(&c0, TIME_UTC);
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
            if (pp.duong == NULL && s_ra.dang_thu) {
                vl = 0.0f;                             /* còn lớp nới để thử: đứng yên một nhịp */
                wl = 0.0f;
            } else if (pp.duong == NULL && !het_khe && (KH_MOI_CHAN_CM <= 0.0f || !kh_moi_chan_truoc(&s_bd, &vt, s_xe, KH_MOI_CHAN_CM)) &&
                       kh_lach_khe(&s_bd, &vt, s_xe, r, e_huong, d_xe, &vl, &wl)) {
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
                pha_thoat_t ph = kh_thoat_buoc(&s_th, &s_bd, &vt, s_xe, d_xe, r, DT, &vl, &wl);
                if (ph == THOAT_XONG) {
                    s_th.pha = THOAT_KHONG;            /* gặp lại đường dạy: bám nó, tìm lại ngay */
                    pp.duong = tp;
                    pp.s = s_xe;
                    tren_day = true;
                    toi_dich_ke = true;
                    t_tim = -1.0f;
                } else if (ph == THOAT_HET && !da_xoa_cam) {
                    da_xoa_cam = true;                 /* như kh_buoc: xoá ô cấm, tìm lại một lần */
                    kh_xoa_cam(&s_bd);
                    s_th.pha = THOAT_KHONG;
                    het_khe = false;
                    pp.duong = NULL;
                    t_tim = -1.0f;
                    vl = 0.0f;
                    wl = 0.0f;
                } else if (ph == THOAT_HET &&
                           !kh_duong_day_trong(&s_bd, s_xe, fmaxf(KH_MU_CM, s_th.s_cham - s_xe + 10.0f))) {
                    kq.ket = true;                     /* vật mới trên đường dạy: dừng an toàn */
                    break;
                } else if (ph == THOAT_HET) {
                    s_th.pha = THOAT_KHONG;            /* như kh_buoc: không dừng, bám đường dạy chậm KH_MU_CM */
                    pp.duong = tp;
                    pp.s = s_xe < 0.0f ? 0.0f : s_xe;
                    tren_day = true;
                    toi_dich_ke = true;
                    mu_den = s_xe + fmaxf(KH_MU_CM, s_th.s_cham - s_xe + 10.0f);
                    kq.so_mu++;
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
                if ((kh_dang_gan_vat(r) || s_xe < mu_den) && vl > KH_V_GAN_CMS) {
                    vl = KH_V_GAN_CMS;                 /* như buoc_chay: gần vật thì chậm */
                }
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
    kq.ra_rao = kq.lech_max > 18.0f;
    kq.cach_dich = hypotf(vt.x - s_cuoi_x, vt.y - s_cuoi_y);
    return kq;
}

static ket_qua_chay_t chay(float x0, float th0_lech)
{
    return chay_bt(x0, th0_lech, false);
}

static void bao(const char *ten, ket_qua_chay_t kq, bool phai_ve)
{
    bool dat = !kq.cham && !kq.ra_rao && (phai_ve ? (kq.ve_dich && kq.cach_dich <= 3.0f) : (kq.ve_dich || kq.ket));
    printf("%-44s %s t=%5.1fs cách vật ít nhất %5.1f cm, lệch tối đa %4.1f cm, cách đích %4.1f cm, "
           "tìm %u lần, phanh %u, cấm %u, thoát %u%s\n",
           ten, kq.ve_dich ? "VỀ ĐÍCH" : (kq.ket ? "KẸT    " : "HẾT GIỜ"), (double)kq.t, (double)kq.ho_min,
           (double)kq.lech_max, (double)kq.cach_dich, kq.so_lan_tim, kq.so_phanh, kq.so_cam, kq.so_thoat, dat ? "" : "  <-- HỎNG");
    if (kq.ho_min < 1.0f) {
        printf("    sát nhất ở (%.1f, %.1f) hướng %.0f độ, lệnh v %.1f w %.2f, lúc %s\n", (double)kq.x_min, (double)kq.y_min,
               (double)(kq.th_min * 57.3f), (double)kq.v_min, (double)kq.w_min,
               kq.giai_min == 1 ? "an toàn lùi" : (kq.giai_min == 2 ? "không có đường" : (kq.giai_min == 3 ? "bám đường dạy" : "bám đường kế hoạch")));
        for (int q = 0; q < s_so_khoi; q++) {
            printf("    khối (%.1f, %.1f)\n", (double)s_khoi[q].x, (double)s_khoi[q].y);
        }
    }
    KIEM(!kq.cham, "%s: thân xe chạm vật", ten);
    KIEM(!kq.ra_rao, "%s: ra quá hàng rào (%.1f cm)", ten, (double)kq.lech_max);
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
        s_khoi[k].hien_khi_y = -1e9f;
    }
}

static uint32_t s_lcg = 12345U;
static float ngau_nhien(float lo, float hi)
{
    s_lcg = s_lcg * 1664525U + 1013904223U;
    return lo + (hi - lo) * (float)(s_lcg >> 8) / 16777216.0f;
}

int main(void)
{
    char ten[64];
    int so_ket_that = 0, so_kha_thi = 0, so_ve = 0;

    setvbuf(stdout, NULL, _IONBF, 0);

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
    /* Khe quá hẹp (10,5 cm) ngay trên đường, lối vòng bên phải sát hàng rào; khối phải hiện ra
     * bất ngờ khi xe tới 55 cm. 28/11: tính cả tấm ToF (nửa rộng 4,7 cm) và hở tối thiểu 2 cm thì
     * tâm xe phải ra tới 16 cm, đúng hàng rào: không còn lối, xe phải dừng an toàn, không chạm. */
    {
        const float a[] = { -16.25f, 80.0f, 4.25f, 80.0f };
        dat_khoi(2, a);
        s_khoi[1].hien_khi_y = 55.0f;
        bao("khe 10,5 cm không lọt, lối vòng sát rào (phải dừng)", chay(0.0f, 0.0f), false);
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
        /* 28/11: xe gồm tấm ToF rộng ~9,4 cm, hở tối thiểu 2 cm: khe >= 13 cm phải qua, hẹp hơn thì dừng. */
        snprintf(ten, sizeof ten, "khe hẹp %.1f cm giữa 2 khối%s", (double)g, g10 >= 130 ? "" : " (phải dừng)");
        /* Khe >= 12 cm (dư >= 1,9 cm mỗi bên) phải lách qua; hẹp hơn thì dừng, không chạm. */
        bao(ten, chay(0.0f, 0.0f), g10 >= 130);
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

    /* 28/11 (xe thật lẹm khối khi KHÔNG có vật ngẫu nhiên): Lượt 1 dạy thẳng 200 cm giữa các khối
     * cũ, cách mỗi khối 3 cm (tính cả tấm ToF), và ghi số đo ToF thật. Lượt 2 đặt xe lệch / nghiêng
     * mà xe không biết (vật dời ngược lại trong hệ toạ độ của xe), phân loại vật cũ / mới như xe.
     * Không vật ngẫu nhiên: không được chạm, không đi vòng vô cớ (lệch <= 3 cm). Có vật ngẫu nhiên
     * trên lối: vòng qua hoặc dừng an toàn, không chạm vật cũ lẫn mới. Nghiêng chỉ tới 0,5 độ:
     * nghiêng 1 độ thì ở 185 cm khối đã lệch ~3 cm so với chỗ xe tưởng, đường cũ thật sự đâm vào
     * khối (mô phỏng không có lm_sua_tof chỉnh lại bằng ToF chéo như xe thật): xe dừng an toàn. */
    {
        /* Mặt khối cách vệt 4,7 + 3 = 7,7 cm: tâm khối ở +-12,7. Cổng cuối hẹp hơn (+-12,2). */
        const float cu[] = { -12.7f, 40.0f, 12.7f, 70.0f, -12.7f, 160.0f, -12.2f, 185.0f, 12.2f, 185.0f };
        const int n_cu = 5;
        dat_khoi(n_cu, cu);
        lai_mau_bat_dau();
        for (int i = 0; i <= 2000; i++) {                 /* Lượt 1: thẳng dọc +Y, ghi ToF thật */
            vi_tri_t v1 = { 0.0f, 0.1f * (float)i, 1.5707963f };
            uint16_t r1[4];
            s_xe_y = v1.y;
            doc_tof(&v1, r1);
            for (int k = 0; k < 4; k++) {
                r1[k] = r1[k] >= 8190U ? 65535U : r1[k];
            }
            lai_mau_dat_tof(r1[0], r1[3], r1[1], r1[2]);
            lai_mau_nap_diem(0.0f, v1.y);
        }
        lai_mau_dung();
        KIEM(lai_mau_dung_duong() == NULL, "dạy đường có khối cũ thất bại");
        s_cuoi_x = 0.0f;
        s_cuoi_y = 200.0f;
        s_phan_loai = true;
        static const float lech[][3] = { { 0, 0, 0 }, { 1.5f, 0, 0 }, { -1.5f, 0, 0 }, { 0, 3.0f, 0 }, { 0, -3.0f, 0 },
                                         { 0, 0, 0.5f }, { 0, 0, -0.5f }, { 1.0f, 2.0f, 0.5f }, { -1.0f, -2.0f, -0.5f } };
        for (int ngau = 0; ngau <= 1; ngau++) {
            for (int l = 0; l < 9; l++) {
                /* Xe đặt lệch (dx sang phải, dy lên trước) và nghiêng a độ: trong hệ của xe, vật dời
                 * ngược lại. Khối giữ trục thẳng (chỉ tâm xoay theo), đủ cho nghiêng vài độ. */
                float dx = lech[l][0], dy = lech[l][1], a = -lech[l][2] * 0.0174533f;
                s_so_khoi = 0;
                for (int k = 0; k < n_cu + ngau; k++) {
                    float kx = k < n_cu ? cu[2 * k] : 0.0f, ky = k < n_cu ? cu[2 * k + 1] : 115.0f;   /* vật mới giữa lối */
                    float ux = kx - dx, uy = ky - dy;
                    s_khoi[k].x = ux * cosf(a) - uy * sinf(a);
                    s_khoi[k].y = ux * sinf(a) + uy * cosf(a);
                    s_khoi[k].hien_khi_y = -1e9f;
                    s_so_khoi++;
                }
                snprintf(ten, sizeof ten, "khối cũ, %s, đặt lệch %+.1f/%+.1f cm, %+.0f độ", ngau ? "có vật mới" : "không vật mới",
                         (double)lech[l][0], (double)lech[l][1], (double)lech[l][2]);
                ket_qua_chay_t kq = chay(0.0f, 0.0f);
                bao(ten, kq, !ngau);
                if (!ngau) {
                    KIEM(kq.lech_max <= 3.0f, "%s: đi vòng vô cớ, lệch %.1f cm", ten, (double)kq.lech_max);
                }
            }
        }
        /* 28/11 (xe thật): đặt lệch ngang 3 cm (khối cũ một bên lấn sát thân), và vật mới đặt sát
         * ngay mép trong một khối cũ (xe tưởng là khối cũ, không né, tông). Phải không chạm. */
        for (int ca = 0; ca < 4; ca++) {
            float dx = ca == 0 ? 3.0f : (ca == 1 ? -3.0f : 0.0f);
            s_so_khoi = 0;
            for (int k = 0; k < n_cu; k++) {
                s_khoi[k].x = cu[2 * k] - dx;
                s_khoi[k].y = cu[2 * k + 1];
                s_khoi[k].hien_khi_y = -1e9f;
                s_so_khoi++;
            }
            if (ca >= 2) {                                /* vật mới dính mép trong khối cũ ở (-12,7, 160) hoặc (12,7, 70) */
                s_khoi[s_so_khoi].x = ca == 2 ? -2.7f : 2.7f;
                s_khoi[s_so_khoi].y = ca == 2 ? 160.0f : 70.0f;
                s_khoi[s_so_khoi].hien_khi_y = -1e9f;
                s_so_khoi++;
            }
            snprintf(ten, sizeof ten, ca < 2 ? "khối cũ, đặt lệch ngang %+.0f cm" : "khối cũ, vật mới dính khối cũ (%.0f)",
                     ca < 2 ? (double)dx : (double)(ca == 2 ? 160 : 70));
            ket_qua_chay_t kq = chay(0.0f, 0.0f);
            bao(ten, kq, false);
        }
        s_phan_loai = false;
    }

    /* 28/11 (xe thật 04:39): Lượt 1 đi qua khe 13 cm giữa hai khối cũ; Lượt 2 một vật mới chặn
     * đúng khe đó. Trước đây xe bò vào khe tới 3,8 cm, lùi 3 cm, lao lại vào vật rồi đứng im vì
     * không dám lùi giữa hai khối. Phải: không chạm, không phanh gấp lặp lại, và lùi ra được:
     * có lối vòng thì đi (b), không có thì dừng an toàn (a). */
    for (int co_loi = 0; co_loi <= 1; co_loi++) {
        /* (a) hai khối ±11,5 ở 120 cm, ngoài khe không còn chỗ trong hàng rào 16 cm.
         * (b) khối phải dời ra 28 cm: bên phải khối giữa có lối rộng 18 cm. Lối 16 cm (khối ở 26) xe dừng an toàn: nón ToF vẽ vật to hơn thật ~3 cm. */
        const float cu2[] = { -11.5f, 120.0f, co_loi ? 28.0f : 11.5f, 120.0f, -12.7f, 40.0f, 12.7f, 70.0f };
        dat_khoi(4, cu2);
        lai_mau_bat_dau();
        for (int i = 0; i <= 2000; i++) {
            vi_tri_t v1 = { 0.0f, 0.1f * (float)i, 1.5707963f };
            uint16_t r1[4];
            s_xe_y = v1.y;
            doc_tof(&v1, r1);
            for (int k = 0; k < 4; k++) {
                r1[k] = r1[k] >= 8190U ? 65535U : r1[k];
            }
            lai_mau_dat_tof(r1[0], r1[3], r1[1], r1[2]);
            lai_mau_nap_diem(0.0f, v1.y);
        }
        lai_mau_dung();
        KIEM(lai_mau_dung_duong() == NULL, "dạy đường qua khe thất bại");
        s_cuoi_x = 0.0f;
        s_cuoi_y = 200.0f;
        s_phan_loai = true;
        const float them[] = { -11.5f, 120.0f, co_loi ? 28.0f : 11.5f, 120.0f, -12.7f, 40.0f, 12.7f, 70.0f, 0.0f, 120.0f };
        dat_khoi(5, them);                             /* vật mới chặn giữa khe */
        ket_qua_chay_t kq = chay(0.0f, 0.0f);
        bao(co_loi ? "khe Lượt 1 bị bịt, có lối vòng bên phải" : "khe Lượt 1 bị bịt, không còn lối (phải dừng)", kq, co_loi != 0);
        KIEM(kq.so_phanh <= 1, "khe bị bịt: phanh gấp %u lần (xe lao lại vào vật)", kq.so_phanh);
        s_phan_loai = false;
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

    printf("bố trí ngẫu nhiên: %d bị chắn thật (dừng an toàn là đúng); %d / %d bố trí có đường qua thì về đích\n",
           so_ket_that, so_ve, so_kha_thi);
    KIEM(so_ve * 5 >= so_kha_thi * 4, "chỉ %d / %d bố trí có đường qua về được đích (cần >= 80%%)", so_ve, so_kha_thi);
    printf("  lâu nhất khi có đường %.2f ms, khi bế tắc (thử đủ các lớp) %.2f ms\n", s_tg_max_co, s_tg_max_khong);
    printf("thời gian kh_tim trên máy tính: trung bình %.3f ms, lâu nhất %.2f ms (%ld lần)\n", s_tg_tong / (double)s_so_tim, s_tg_max, s_so_tim);
    printf("test_ke_hoach: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
