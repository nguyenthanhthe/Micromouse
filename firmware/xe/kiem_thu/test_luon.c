/* Test trên máy tính: bộ "luồn" qua vật khi tới gần (22/11/2026).
 *
 * Mô phỏng cả cú né: xe chạy thẳng dọc +Y ở 10 cm/s trên đường dạy x = 0, gặp một hay
 * hai khối 10 x 10 cm. Tia 4 ToF lấy đúng vị trí và góc gắn trên xe, đọc 30 lần/giây.
 * ToF thấy vật trong hành lang đủ NE_GAN_SO_MAU mẫu thì phanh, chọn bên bằng
 * lai_mau_chon_ben_gan(), rồi giao bánh cho lai_mau_luon_buoc() mỗi 10 ms (mốc ngang là
 * điểm đường dạy, như lm_ne_gan). Luồn xong thì bám lại đường x = 0 kiểu pure pursuit
 * (nhìn trước 7,5 cm) và vẫn canh vật như firmware (né tối đa 2 lần mỗi lượt).
 * Bánh xe theo lệnh trễ bậc một 60 ms. Thân xe: mũi 6,3 cm, đuôi 3,0 cm, nửa rộng 4,1 cm.
 *
 * Đạt khi: thân xe luôn cách mọi khối >= 1 cm, không lệch quá hàng rào 18 cm, luồn xong
 * (lệch < 2 cm lúc trả cho bộ bám), và cuối cùng về lại đường (|x| < 1,5 cm).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_luon
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "xe.h"

#define MUI_CM     6.3f
#define DUOI_CM    3.0f
#define NUA_XE_CM  4.1f
#define NUA_KHOI   5.0f
#define KHOI_Y     60.0f
#define DT         0.01f

static const float k_tof_x[4] = { 4.95f, 5.56f, 5.78f, 5.84f };
static const float k_tof_y[4] = { 3.86f, 1.98f, -0.65f, -3.00f };
static const float k_tof_goc[4] = { 0.6981f, 0.1745f, -0.1745f, -0.6981f };

static int s_dat, s_hong;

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

/* Các khối trên sân (tâm, cm). */
static float s_kx[4], s_ky[4];
static int s_so_khoi;

/* Tia (px, py) hướng a gặp khối tâm (cx, cy): trả về mm, 65535 nếu không gặp trong 2 m. */
static uint16_t tia_mot_khoi(float px, float py, float a, float cx, float cy)
{
    float t0 = 0.0f, t1 = 200.0f;
    float lo[2] = { cx - NUA_KHOI, cy - NUA_KHOI }, hi[2] = { cx + NUA_KHOI, cy + NUA_KHOI };
    float p[2] = { px, py }, d[2] = { cosf(a), sinf(a) };

    for (int k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (p[k] < lo[k] || p[k] > hi[k]) {
                return 65535U;
            }
            continue;
        }
        float ta = (lo[k] - p[k]) / d[k], tb = (hi[k] - p[k]) / d[k];
        if (ta > tb) {
            float tmp = ta;
            ta = tb;
            tb = tmp;
        }
        t0 = fmaxf(t0, ta);
        t1 = fminf(t1, tb);
        if (t0 > t1) {
            return 65535U;
        }
    }
    return (uint16_t)lroundf(t0 * 10.0f);
}

static void doc_tof(float x, float y, float th, uint16_t r[4])
{
    for (int i = 0; i < 4; i++) {
        float px = x + k_tof_x[i] * cosf(th) - k_tof_y[i] * sinf(th);
        float py = y + k_tof_x[i] * sinf(th) + k_tof_y[i] * cosf(th);
        r[i] = 65535U;
        for (int k = 0; k < s_so_khoi; k++) {
            uint16_t d = tia_mot_khoi(px, py, th + k_tof_goc[i], s_kx[k], s_ky[k]);
            r[i] = d < r[i] ? d : r[i];
        }
    }
}

/* Khoảng cách nhỏ nhất từ viền thân xe tới các khối (0 = chạm hoặc chồng lên). */
static float cach_than(float x, float y, float th)
{
    float best = 1e9f;
    for (int k = 0; k <= 40; k++) {
        float u = (float)k / 40.0f;
        float vien[4][2] = {
            { -DUOI_CM + u * (MUI_CM + DUOI_CM), NUA_XE_CM },
            { -DUOI_CM + u * (MUI_CM + DUOI_CM), -NUA_XE_CM },
            { MUI_CM, -NUA_XE_CM + u * 2.0f * NUA_XE_CM },
            { -DUOI_CM, -NUA_XE_CM + u * 2.0f * NUA_XE_CM },
        };
        for (int e = 0; e < 4; e++) {
            float px = x + vien[e][0] * cosf(th) - vien[e][1] * sinf(th);
            float py = y + vien[e][0] * sinf(th) + vien[e][1] * cosf(th);
            for (int q = 0; q < s_so_khoi; q++) {
                float dx = fabsf(px - s_kx[q]) - NUA_KHOI, dy = fabsf(py - s_ky[q]) - NUA_KHOI;
                float d = (dx <= 0.0f && dy <= 0.0f) ? 0.0f : hypotf(fmaxf(dx, 0.0f), fmaxf(dy, 0.0f));
                best = fminf(best, d);
            }
        }
    }
    return best;
}

/* Một lần chạy qua các khối s_kx/s_ky. In một dòng tóm tắt; trả về true nếu đạt. */
static bool chay_ten(const char *ten, bool bat_buoc)
{
    float x = 0.0f, y = 0.0f, th = 1.5707963f, v = 10.0f, w = 0.0f, vl = 10.0f, wl = 0.0f;
    uint16_t r[4] = { 65535U, 65535U, 65535U, 65535U };
    unsigned chuoi[4] = { 0 }, dem_tof = 0U, so_ne = 0U, so_doi = 0U;
    luon_t l = { 0 };
    int pha_cu = -1, ben = 0, cb = -1;
    float thong = 1e9f, lech_max = 0.0f, y_ne = 0.0f, y_xong = 0.0f, x_xong = 0.0f, y_cuoi = 0.0f;
    enum { TIEN, PHANH, LUON, BAM_LAI, DUNG } giai = TIEN;
    bool da_luon = false;
    char nhat_ky[64] = "";

    for (int k = 0; k < s_so_khoi; k++) {
        y_cuoi = fmaxf(y_cuoi, s_ky[k] + 50.0f);   /* đường dạy dài tới đây */
    }
    for (int buoc = 0; buoc < 15000 && y < y_cuoi; buoc++) {
        if (++dem_tof >= 3U) {                    /* ToF đọc ~30 Hz */
            dem_tof = 0U;
            doc_tof(x, y, th, r);
        }
        switch (giai) {
        case TIEN:
        case BAM_LAI:
            if (giai == TIEN) {
                vl = 10.0f;
                wl = 0.0f;
            } else {
                /* pure pursuit về đường x = 0, nhìn trước 7,5 cm */
                float gx = -x, gy = 7.5f;
                float ex = gx * cosf(th) + gy * sinf(th), ey = -gx * sinf(th) + gy * cosf(th);
                vl = 10.0f;
                wl = vl * 2.0f * ey / (ex * ex + ey * ey);
            }
            /* né tối đa DET_MAX = 2 lần mỗi lượt (như lm_phat_hien_gan) */
            for (int i = 0; i < 4 && dem_tof == 0U && so_ne < 2U; i++) {
                /* điểm chạm phải nằm trong hành lang quanh đường x = 0 (như lm_bi_chan / lm_cheo_chan) */
                float px = x + k_tof_x[i] * cosf(th) - k_tof_y[i] * sinf(th);
                float hx = px + 0.1f * (float)r[i] * cosf(th + k_tof_goc[i]);
                bool cheo = i == 0 || i == 3;
                bool chan = r[i] <= (cheo ? NE_GAN_CHEO_KICH_MM : NE_GAN_KICH_MM) &&
                            fabsf(hx) <= LM_HANH_LANG_CM + (cheo ? NE_GAN_CHEO_THEM_CM : 0.0f);
                chuoi[i] = chan ? chuoi[i] + 1U : 0U;
                if (chuoi[i] >= NE_GAN_SO_MAU && giai != PHANH) {
                    giai = PHANH;
                    cb = i;
                }
            }
            break;
        case PHANH:
            vl = 0.0f;
            wl = 0.0f;
            if (fabsf(v) < 0.2f) {
                doc_tof(x, y, th, r);
                ben = lai_mau_chon_ben_gan(r[0], r[1], r[2], r[3]);
                if (ben == 0 && (cb == 0 || cb == 3) && r[3 - cb] > NE_GAN_CHEO_THAY_MM) {
                    ben = cb == 0 ? -1 : 1;           /* như lm_ne_gan: chỉ ToF chéo báo */
                }
                if (ben == 0) {
                    giai = DUNG;
                    break;
                }
                /* mốc là điểm đường dạy (0, y), như lm_ne_gan */
                lai_mau_luon_bat_dau(&l, 0.0f, y, 1.5707963f, ben,
                                     (r[1] <= NE_GAN_TRUOC_THAY_MM && r[2] <= NE_GAN_TRUOC_THAY_MM) ? LUON_NGANG_HAI_TRUOC_CM
                                                                                                  : LUON_NGANG_CM,
                                     y_cuoi - y);
                so_ne++;
                memset(chuoi, 0, sizeof chuoi);
                y_ne = y;
                giai = LUON;
            }
            break;
        case LUON: {
            pha_luon_t p = lai_mau_luon_buoc(&l, x, y, th, r, DT, &vl, &wl);
            so_doi = l.so_lan_doi > so_doi ? l.so_lan_doi : so_doi;
            if ((int)p != pha_cu) {
                pha_cu = (int)p;
                size_t n = strlen(nhat_ky);
                if (n + 3 < sizeof nhat_ky) {
                    nhat_ky[n] = (char)('0' + (int)p);
                    nhat_ky[n + 1] = '\0';
                }
            }
            if (p == LUON_XONG) {
                giai = BAM_LAI;
                da_luon = true;
                y_xong = y;
                x_xong = fmaxf(x_xong, fabsf(x));
            } else if (p == LUON_THAT_BAI) {
                giai = DUNG;
            }
            break;
        }
        case DUNG:
            vl = 0.0f;
            wl = 0.0f;
            break;
        }
        if (giai == DUNG) {
            break;
        }
        /* bánh xe trễ bậc một 60 ms, phanh gấp hơn */
        float tau = (giai == PHANH) ? 0.03f : 0.06f;
        v += (vl - v) * DT / tau;
        w += (wl - w) * DT / tau;
        x += v * cosf(th) * DT;
        y += v * sinf(th) * DT;
        th += w * DT;
        thong = fminf(thong, cach_than(x, y, th));
        lech_max = fmaxf(lech_max, fabsf(x));
    }

    bool dat = thong >= 1.0f && lech_max <= 18.0f && giai == BAM_LAI && fabsf(x) < 1.5f && x_xong < 2.0f;
    printf("%s: né %-5s pha %s, cách khối ít nhất %.1f cm, lệch tối đa %.1f cm, luồn xong lệch %.1f cm sau %.0f cm, "
           "cuối x = %+.1f, né %u lần, đổi hướng %u lần%s\n",
           ten, ben > 0 ? "trái" : (ben < 0 ? "phải" : "-"), nhat_ky, (double)thong, (double)lech_max,
           (double)(da_luon ? x_xong : 0.0f), (double)(y_xong - y_ne), (double)x, so_ne, so_doi,
           dat ? "" : (bat_buoc ? "  <-- HỎNG" : "  (ngoài phạm vi, chỉ xem)"));
    if (bat_buoc) {
        KIEM(thong >= 1.0f, "%s: thân xe chỉ cách khối %.1f cm", ten, (double)thong);
        KIEM(lech_max <= 18.0f, "%s: lệch %.1f cm, quá hàng rào", ten, (double)lech_max);
        KIEM(giai == BAM_LAI, "%s: không luồn xong (giai đoạn %d)", ten, (int)giai);
        KIEM(x_xong < 2.0f, "%s: luồn xong còn lệch đường %.1f cm", ten, (double)x_xong);
        KIEM(fabsf(x) < 1.5f, "%s: không về lại đường, x = %.1f", ten, (double)x);
    }
    return dat;
}

static bool chay(float cx, bool bat_buoc)
{
    char ten[40];
    s_so_khoi = 1;
    s_kx[0] = cx;
    s_ky[0] = KHOI_Y;
    snprintf(ten, sizeof ten, "khối lệch %+4.1f cm", (double)cx);
    return chay_ten(ten, bat_buoc);
}

static bool chay_hai(const char *ten, float x1, float y1, float x2, float y2)
{
    s_so_khoi = 2;
    s_kx[0] = x1;
    s_ky[0] = y1;
    s_kx[1] = x2;
    s_ky[1] = y2;
    return chay_ten(ten, true);
}

int main(void)
{
    /* Mọi khối mà thân xe (nửa rộng 4,1 cm) sẽ quẹt nếu chạy thẳng: |cx| < 9,1 cm. */
    for (int i = -18; i <= 18; i++) {
        chay(0.5f * (float)i, true);
    }
    /* Hai vật (xe thật 22/11: né vật 1 xong đâm thẳng vật 2). Đi +Y thì trái là -X. */
    chay_hai("2 vật: vật 2 trên đường, sau vật 1 50 cm", 0.0f, 60.0f, 0.0f, 110.0f);
    chay_hai("2 vật: vật 2 trên đường, sau vật 1 40 cm", 0.0f, 60.0f, 0.0f, 100.0f);
    chay_hai("2 vật: vật 2 trên đường, sau vật 1 30 cm", 0.0f, 60.0f, 0.0f, 90.0f);
    chay_hai("2 vật: vật 2 chắn làn né trái", 0.0f, 60.0f, -13.0f, 80.0f);
    chay_hai("2 vật: vật 2 chắn làn né phải", 4.0f, 60.0f, 14.0f, 80.0f);
    chay_hai("2 vật: vật 2 lệch bên kia, sau 35 cm", 2.0f, 60.0f, -6.0f, 95.0f);
    /* Khối chỉ sát bên đường, xe đi thẳng không chạm: chỉ in ra để xem. */
    chay(10.0f, false);
    chay(-10.0f, false);
    printf("test_luon: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
