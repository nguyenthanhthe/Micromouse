/* Test trên máy tính: Lượt 2 gặp khối 10 cm lệch đường đã dạy (22/11/2026).
 *
 * Đường dạy thẳng 2 m dọc trục +Y (x = 0). Khối 10 x 10 cm có tâm (cx, 105), mặt gần ở
 * y = 100, cx chạy từ -9 đến +9 cm. Với mỗi cx:
 *   1. Nếu thân xe (nửa bề rộng 4,1 cm) sẽ quẹt khối thì điểm tia ToF trước chạm khối phải
 *      nằm trong hành lang phát hiện LM_HANH_LANG_CM, để xe phanh hoặc né chứ không đâm.
 *      (Hành lang cũ 3,5 cm bỏ sót khối lệch 9 cm: lần chạy 22/11 xe đâm và báo "picked up".)
 *   2. Né về phía trống (xa khối): đường né đã làm mượt cách khối ít nhất 5 cm.
 *   3. Đường né nhập lại đường dạy sau khối, trong hàng rào.
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_ne_vat
 */
#include <math.h>
#include <stdio.h>

#include "xe.h"

#define NUA_XE_CM   4.1f      /* sim/params.py BODY_HALF_WIDTH */
#define NUA_KHOI_CM 5.0f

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

static void day_duong_thang(void)
{
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        lai_mau_dat_tof(65535U, 65535U, 65535U, 65535U);   /* lúc dạy không có gì quanh đường */
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    lai_mau_dung();
    KIEM(lai_mau_dung_duong() == NULL, "dựng đường dạy thất bại");
}

/* Khoảng cách từ (x, y) tới hình vuông khối tâm (cx, 105). */
static float cach_khoi(float x, float y, float cx)
{
    float dx = fabsf(x - cx) - NUA_KHOI_CM, dy = fabsf(y - 105.0f) - NUA_KHOI_CM;
    return hypotf(dx > 0.0f ? dx : 0.0f, dy > 0.0f ? dy : 0.0f);
}

int main(void)
{
    static lam_muot_t ra;
    diem_duong_t dong[LAI_MAU_NE_SO_DIEM];
    float nhap_lai;

    day_duong_thang();

    for (int i = -9; i <= 9; i++) {
        float cx = (float)i;
        /* Điểm tia ToF trước chạm khối: điểm của mặt gần gần đường nhất. */
        float hx = fminf(fmaxf(0.0f, cx - NUA_KHOI_CM), cx + NUA_KHOI_CM), hy = 100.0f;
        bool quet = fabsf(cx) - NUA_KHOI_CM < NUA_XE_CM;

        /* 1. Thân xe sẽ quẹt khối thì khối phải nằm trong hành lang phát hiện. */
        if (quet) {
            KIEM(fabsf(hx) <= LM_HANH_LANG_CM, "khối lệch %d cm quẹt thân xe nhưng ngoài hành lang %.1f cm",
                 i, (double)LM_HANH_LANG_CM);
        }
        if (!quet) {
            continue;
        }

        /* 2-3. Né về phía xa khối (đi +Y thì bên trái là -X). Khối ở giữa: thử cả hai bên. */
        for (int ben = -1; ben <= 1; ben += 2) {
            bool xa_khoi = (cx > 0.0f && ben == 1) || (cx < 0.0f && ben == -1) || cx == 0.0f;
            if (!xa_khoi) {
                continue;
            }
            bool co = lai_mau_duong_ne(0.0f, 88.0f, 1.5707963f, hx, hy, ben, dong, &nhap_lai) &&
                      lam_muot_dung(&ra, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
            KIEM(co, "khối lệch %d cm, né bên %d: không dựng được đường né", i, ben);
            if (!co) {
                continue;
            }
            float thong = 1e9f;
            for (uint16_t k = 0U; k < ra.duong.n; k++) {
                float d = cach_khoi(0.1f * (float)ra.duong.diem[k].x_mm, 0.1f * (float)ra.duong.diem[k].y_mm, cx);
                thong = fminf(thong, d);
            }
            KIEM(thong >= NUA_XE_CM + 0.9f, "khối lệch %d cm, né bên %d: chỉ cách khối %.1f cm", i, ben, (double)thong);
            KIEM(nhap_lai > 110.0f, "khối lệch %d cm: nhập lại đường ở %.0f cm, trước cả khối", i, (double)nhap_lai);
            printf("khối lệch %+3d cm, né %s: cách khối %.1f cm, nhập lại ở %.0f cm\n", i,
                   ben > 0 ? "trái" : "phải", (double)thong, (double)nhap_lai);
        }
    }

    /* ---- Né khi tới gần: chọn hướng theo cảm biến nào thấy vật -------------------- */
    {
        const uint16_t X = 65535U, G = 45U, C = 80U;   /* không thấy / ToF trước thấy sát / ToF chéo thấy */
        struct { uint16_t dl, fl, fr, dr; int ben; const char *ten; } bang[] = {
            { X, X, X, X,  0, "không thấy gì" },
            { C, X, X, X,  0, "chỉ chéo trái: vật bên cạnh, không né" },
            { X, X, X, C,  0, "chỉ chéo phải: vật bên cạnh, không né" },
            { X, G, X, X, -1, "chỉ trước trái -> né phải" },
            { C, G, X, X, -1, "trước trái + chéo trái -> né phải" },
            { X, X, G, X,  1, "chỉ trước phải -> né trái" },
            { X, X, G, C,  1, "trước phải + chéo phải -> né trái" },
            { X, G, G, X,  1, "hai trước, hai bên trống bằng nhau -> né trái" },
            { 300U, G, G, 150U, 1, "hai trước, bên trái rộng hơn -> né trái" },
            { 150U, G, G, 300U, -1, "hai trước, bên phải rộng hơn -> né phải" },
            { C, G, G, X, -1, "hai trước + chéo trái (3 ToF) -> né phải" },
            { X, G, G, C,  1, "hai trước + chéo phải (3 ToF) -> né trái" },
            { X, G, X, C,  1, "trước trái + chéo phải: phải bị chặn -> đổi sang trái" },
            { C, X, G, X, -1, "trước phải + chéo trái: trái bị chặn -> đổi sang phải" },
            { C, G, X, C,  0, "trước trái + hai chéo: kẹt hai bên" },
            { C, G, G, C,  0, "cả 4 ToF: chắn kín" },
        };
        for (unsigned k = 0; k < sizeof bang / sizeof bang[0]; k++) {
            int b = lai_mau_chon_ben_gan(bang[k].dl, bang[k].fl, bang[k].fr, bang[k].dr);
            KIEM(b == bang[k].ben, "%s: được %d, mong %d", bang[k].ten, b, bang[k].ben);
        }
        printf("chọn hướng né theo cảm biến: %u trường hợp\n", (unsigned)(sizeof bang / sizeof bang[0]));
    }

    /* ---- Né khi tới gần: xe dừng cách mặt vật 2-4 cm, đi ngang, qua vật, nhập lại ------- */
    for (int g10 = 20; g10 <= 40; g10 += 10) {
        float g = 0.1f * (float)g10;                      /* khoảng mũi xe tới mặt vật, cm */
        const float y0 = 50.0f, mui = 6.3f, tof_x = 5.7f; /* mũi trước trục 6,3 cm; ToF trước 5,7 cm */
        float mat = y0 + mui + g;                         /* mặt gần của khối */

        /* Xoay tại chỗ: góc thân xe quét bán kính hypot(6,3; 4,1) = 7,5 cm quanh trục bánh. */
        KIEM(hypotf(mui, NUA_XE_CM) < mui + g, "dừng cách %.1f cm: xoay tại chỗ chạm vật", (double)g);
        for (int i = -4; i <= 4; i += 4) {
            float cx = (float)i;
            for (int ben = -1; ben <= 1; ben += 2) {
                if ((cx > 0.0f && ben == -1) || (cx < 0.0f && ben == 1)) {
                    continue;                              /* chỉ né về phía xa khối */
                }
                bool co = lai_mau_duong_ne_gan(0.0f, y0, 1.5707963f, ben, mat - y0 - tof_x, dong, &nhap_lai) &&
                          lam_muot_dung(&ra, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
                KIEM(co, "né gần (cách %.1f cm, lệch %d, bên %d): không dựng được đường", (double)g, i, ben);
                if (!co) {
                    continue;
                }
                float thong = 1e9f;
                for (uint16_t k = 0U; k < ra.duong.n; k++) {
                    float px = 0.1f * (float)ra.duong.diem[k].x_mm, py = 0.1f * (float)ra.duong.diem[k].y_mm;
                    float dx = fabsf(px - cx) - NUA_KHOI_CM;
                    float dy = py < mat ? mat - py : (py > mat + 10.0f ? py - mat - 10.0f : 0.0f);
                    thong = fminf(thong, hypotf(dx > 0.0f ? dx : 0.0f, dy));
                }
                KIEM(thong >= NUA_XE_CM + 0.9f, "né gần (cách %.1f cm, lệch %d, bên %d): chỉ cách khối %.1f cm",
                     (double)g, i, ben, (double)thong);
                KIEM(nhap_lai > mat + 10.0f, "né gần: nhập lại ở %.0f cm, chưa qua khối (%.0f cm)", (double)nhap_lai,
                     (double)(mat + 10.0f));
                printf("né gần: dừng cách %.0f cm, khối lệch %+d, né %s: cách khối %.1f cm, nhập lại ở %.0f cm\n",
                       (double)g, i, ben > 0 ? "trái" : "phải", (double)thong, (double)nhap_lai);
            }
        }
    }

    printf("test_ne_vat: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
