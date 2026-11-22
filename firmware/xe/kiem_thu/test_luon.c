/* Test trên máy tính: bộ "luồn" qua vật khi tới gần (22/11/2026).
 *
 * Mô phỏng cả cú né: xe chạy thẳng dọc +Y ở 10 cm/s trên đường dạy x = 0, gặp khối
 * 10 x 10 cm tâm (cx, 60). Tia 4 ToF lấy đúng vị trí và góc gắn trên xe, đọc 30 lần/giây.
 * ToF trước thấy <= NE_GAN_KICH_MM đủ NE_GAN_SO_MAU mẫu thì phanh (trượt thêm 1 cm),
 * chọn bên bằng lai_mau_chon_ben_gan(), rồi giao bánh cho lai_mau_luon_buoc() mỗi 10 ms.
 * Luồn xong thì bám lại đường x = 0 kiểu pure pursuit (nhìn trước 7,5 cm).
 * Bánh xe theo lệnh trễ bậc một 60 ms. Thân xe: mũi 6,3 cm, đuôi 3,0 cm, nửa rộng 4,1 cm.
 *
 * Đạt khi: thân xe luôn cách khối >= 1 cm, không lệch quá hàng rào 18 cm, luồn xong,
 * và cuối cùng về lại đường (|x| < 1,5 cm).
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

/* Tia (px, py) hướng a gặp khối tâm (cx, KHOI_Y): trả về mm, 65535 nếu không gặp trong 2 m. */
static uint16_t tia_khoi(float px, float py, float a, float cx)
{
    float dx = cosf(a), dy = sinf(a), t0 = 0.0f, t1 = 200.0f;
    float lo[2] = { cx - NUA_KHOI, KHOI_Y - NUA_KHOI }, hi[2] = { cx + NUA_KHOI, KHOI_Y + NUA_KHOI };
    float p[2] = { px, py }, d[2] = { dx, dy };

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

static void doc_tof(float x, float y, float th, float cx, uint16_t r[4])
{
    for (int i = 0; i < 4; i++) {
        float px = x + k_tof_x[i] * cosf(th) - k_tof_y[i] * sinf(th);
        float py = y + k_tof_x[i] * sinf(th) + k_tof_y[i] * cosf(th);
        r[i] = tia_khoi(px, py, th + k_tof_goc[i], cx);
    }
}

/* Khoảng cách nhỏ nhất từ viền thân xe tới khối (0 = chạm hoặc chồng lên). */
static float cach_than(float x, float y, float th, float cx)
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
            float dx = fabsf(px - cx) - NUA_KHOI, dy = fabsf(py - KHOI_Y) - NUA_KHOI;
            float d = (dx <= 0.0f && dy <= 0.0f) ? 0.0f : hypotf(fmaxf(dx, 0.0f), fmaxf(dy, 0.0f));
            best = fminf(best, d);
        }
    }
    return best;
}

/* Một lần chạy với khối lệch cx. In một dòng tóm tắt; trả về true nếu đạt. */
static bool chay(float cx, bool bat_buoc)
{
    float x = 0.0f, y = 0.0f, th = 1.5707963f, v = 10.0f, w = 0.0f, vl = 10.0f, wl = 0.0f;
    uint16_t r[4] = { 65535U, 65535U, 65535U, 65535U };
    unsigned chuoi[4] = { 0 }, dem_tof = 0U;
    luon_t l = { 0 };
    int pha_cu = -1, ben = 0, cb = -1;
    float thong = 1e9f, lech_max = 0.0f, truot = 0.0f, y_ne = 0.0f, y_xong = 0.0f, x_xong = 99.0f;
    enum { TIEN, PHANH, LUON, BAM_LAI, DUNG } giai = TIEN;
    char nhat_ky[64] = "";

    for (int buoc = 0; buoc < 6000 && y < KHOI_Y + 50.0f; buoc++) {
        if (++dem_tof >= 3U) {                    /* ToF đọc ~30 Hz */
            dem_tof = 0U;
            doc_tof(x, y, th, cx, r);
        }
        switch (giai) {
        case TIEN:
            vl = 10.0f;
            wl = 0.0f;
            for (int i = 0; i < 4 && dem_tof == 0U; i++) {
                /* điểm chạm phải nằm trong hành lang quanh đường x = 0 (như lm_bi_chan / lm_cheo_chan) */
                float px = x + k_tof_x[i] * cosf(th) - k_tof_y[i] * sinf(th);
                float hx = px + 0.1f * (float)r[i] * cosf(th + k_tof_goc[i]);
                bool cheo = i == 0 || i == 3;
                bool chan = r[i] <= (cheo ? NE_GAN_CHEO_KICH_MM : NE_GAN_KICH_MM) &&
                            fabsf(hx) <= LM_HANH_LANG_CM + (cheo ? NE_GAN_CHEO_THEM_CM : 0.0f);
                chuoi[i] = chan ? chuoi[i] + 1U : 0U;
                if (chuoi[i] >= NE_GAN_SO_MAU && giai == TIEN) {
                    giai = PHANH;
                    cb = i;
                }
            }
            break;
        case PHANH:
            vl = 0.0f;
            wl = 0.0f;
            truot += v * DT;
            if (fabsf(v) < 0.2f) {
                doc_tof(x, y, th, cx, r);
                ben = lai_mau_chon_ben_gan(r[0], r[1], r[2], r[3]);
                if (ben == 0 && (cb == 0 || cb == 3) && r[3 - cb] > NE_GAN_CHEO_THAY_MM) {
                    ben = cb == 0 ? -1 : 1;           /* như lm_ne_gan: chỉ ToF chéo báo */
                }
                if (ben == 0) {
                    giai = DUNG;
                    break;
                }
                lai_mau_luon_bat_dau(&l, x, y, 1.5707963f, ben,
                                     (r[1] <= NE_GAN_TRUOC_THAY_MM && r[2] <= NE_GAN_TRUOC_THAY_MM) ? LUON_NGANG_HAI_TRUOC_CM
                                                                                                  : LUON_NGANG_CM);
                y_ne = y;
                giai = LUON;
            }
            break;
        case LUON: {
            pha_luon_t p = lai_mau_luon_buoc(&l, x, y, th, r, DT, &vl, &wl);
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
                y_xong = y;
                x_xong = x;
            } else if (p == LUON_THAT_BAI) {
                giai = DUNG;
            }
            break;
        }
        case BAM_LAI: {
            /* pure pursuit về đường x = 0, nhìn trước 7,5 cm */
            float gx = -x, gy = 7.5f;             /* điểm đích so với xe, khung sân */
            float ex = gx * cosf(th) + gy * sinf(th), ey = -gx * sinf(th) + gy * cosf(th);
            float k = 2.0f * ey / (ex * ex + ey * ey);
            vl = 10.0f;
            wl = vl * k;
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
        {
            float c_ = cach_than(x, y, th, cx);
            thong = fminf(thong, c_);
        }
        lech_max = fmaxf(lech_max, fabsf(x));
    }

    bool dat = thong >= 1.0f && lech_max <= 18.0f && giai == BAM_LAI && fabsf(x) < 1.5f && fabsf(x_xong) < 2.0f;
    printf("khối lệch %+4.1f cm: né %-5s trượt %.1f cm, pha %s, cách khối ít nhất %.1f cm, lệch tối đa %.1f cm, "
           "luồn xong lệch %.1f cm sau %.0f cm, cuối x = %+.1f%s\n",
           (double)cx, ben > 0 ? "trái" : (ben < 0 ? "phải" : "-"), (double)truot, nhat_ky, (double)thong,
           (double)lech_max, (double)fabsf(x_xong), (double)(y_xong - y_ne), (double)x, dat ? "" : (bat_buoc ? "  <-- HỎNG" : "  (ngoài phạm vi, chỉ xem)"));
    if (bat_buoc) {
        KIEM(thong >= 1.0f, "khối lệch %.1f: thân xe chỉ cách khối %.1f cm", (double)cx, (double)thong);
        KIEM(lech_max <= 18.0f, "khối lệch %.1f: lệch %.1f cm, quá hàng rào", (double)cx, (double)lech_max);
        KIEM(giai == BAM_LAI, "khối lệch %.1f: không luồn xong (giai đoạn %d)", (double)cx, (int)giai);
        KIEM(fabsf(x_xong) < 2.0f, "khối lệch %.1f: luồn xong còn lệch đường %.1f cm", (double)cx, (double)x_xong);
        KIEM(fabsf(x) < 1.5f, "khối lệch %.1f: không về lại đường, x = %.1f", (double)cx, (double)x);
    }
    return dat;
}

int main(void)
{
    /* Mọi khối mà thân xe (nửa rộng 4,1 cm) sẽ quẹt nếu chạy thẳng: |cx| < 9,1 cm. */
    for (int i = -18; i <= 18; i++) {
        chay(0.5f * (float)i, true);
    }
    /* Khối chỉ sát bên đường, xe đi thẳng không chạm: chỉ in ra để xem. */
    chay(10.0f, false);
    chay(-10.0f, false);
    printf("test_luon: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
