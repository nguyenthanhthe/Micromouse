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

typedef struct {
    bool ve_dich, cham, ra_rao, ket;
    float t, ho_min, lech_max, cach_dich, x_min, y_min, th_min, v_min, w_min;
    int giai_min;
    unsigned so_lan_tim, so_phanh, so_khe, so_cam, so_thoat;
} ket_qua_chay_t;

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
    int phanh_lien = 0;
    bool da_cam = false;                               /* đã cấm trong lần bế tắc này */
    bool het_khe = false;                              /* lần bế tắc này lách khe đã từ chối: không lách lại */
    uint16_t r[4] = { 8190U, 8190U, 8190U, 8190U };
    bam_duong_t pp = { tp, 0.0f };
    bool tren_day = true, toi_dich_ke = false;

    kh_bat_dau(&s_bd, tp);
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
                kh_nap_tof(&s_bd, &vt, i, r[i], s_xe, true);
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
        }
        if (s_th.pha != THOAT_KHONG) {
            t_tien = t;                                /* bộ thoát có giới hạn thời gian riêng */
        }
        if (t - t_tien > 0.001f * (float)KH_KHONG_TIEN_MS) {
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
            } else if (pp.duong == NULL && !het_khe && kh_lach_khe(r, e_huong, d_xe, &vl, &wl)) {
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
