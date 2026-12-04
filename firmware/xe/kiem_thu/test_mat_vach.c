/* Test trên máy tính cho mắt dò vạch. MAT_VACH_PHAI_DUNG_DUOC = 0: chỉ còn mắt TRÁI (các bài
 * dưới); = 1 (28/11/2026, đã thay SENS2): cả hai mắt (test_hai_mat_*).
 *
 * Kiểm tra bằng code thật của cam_bien.c (phần ITR1502) và an_toan.c, với ADC giả
 * trong gia_lap_phan_cung.c:
 *   - mắt phải hỏng đọc bậy (0 hay 4095) không bao giờ bị tính là thấy vạch;
 *   - hiệu chuẩn nền và hiệu chuẩn trượt chỉ dựa vào mắt trái, mắt phải hỏng không làm hỏng;
 *   - chưa hiệu chuẩn thì báo "chưa", để máy trạng thái không bật phanh theo vạch;
 *   - mắt trái chạm vạch: phanh, lùi, rồi xoay PHẢI (vào trong sân).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_mat_vach
 */
#include <stdio.h>

#include "xe.h"

extern uint16_t gia_lap_adc_trai, gia_lap_adc_phai;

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

/* Một nhịp 1 kHz của lớp an toàn, giống ngat_dieu_khien_1khz() gọi. */
static void nhip(void)
{
    an_toan_nhip_1khz(mat_vach_tren_bang_dinh(VACH_TRAI), mat_vach_tren_bang_dinh(VACH_PHAI));
}

#if !MAT_VACH_PHAI_DUNG_DUOC
static void test_mat_phai_bi_bo_qua(void)
{
    mat_vach_khoi_dong();
    KIEM(!mat_vach_da_hieu_chuan(), "vừa khởi động mà đã báo hiệu chuẩn");

    gia_lap_adc_trai = 3000U;
    for (uint16_t phai = 0U; phai <= 4000U; phai += 1000U) {
        gia_lap_adc_phai = phai;
        KIEM(!mat_vach_tren_bang_dinh(VACH_PHAI), "mắt phải hỏng đọc %u bị tính là vạch", phai);
        KIEM(!mat_vach_tren_bang_dinh(VACH_TRAI), "mắt trái trên nền trắng bị tính là vạch");
    }
    gia_lap_adc_trai = 300U;
    KIEM(mat_vach_tren_bang_dinh(VACH_TRAI), "mắt trái trên băng dính đen (300) không thấy vạch");
}

static void test_hieu_chuan_nen(void)
{
    mat_vach_khoi_dong();
    gia_lap_adc_trai = 3000U;
    gia_lap_adc_phai = 0U;                       /* mắt phải hỏng: đọc 0 như đang trên vạch */
    mat_vach_hieu_chuan_xoa();
    for (int i = 0; i < 200; i++) {
        mat_vach_hieu_chuan_nap();
    }
    KIEM(mat_vach_hieu_chuan_chot(), "hiệu chuẩn nền thất bại vì mắt phải hỏng");
    KIEM(mat_vach_nguong() == 1200U, "ngưỡng %u, mong 1200 (40%% của nền 3000)", mat_vach_nguong());
    KIEM(mat_vach_da_hieu_chuan(), "hiệu chuẩn xong mà vẫn báo chưa");

    /* Nền tối (sai chiều hoặc ITR quá cao): không nhận, giữ trạng thái "chưa". */
    mat_vach_khoi_dong();
    gia_lap_adc_trai = 900U;
    mat_vach_hieu_chuan_xoa();
    for (int i = 0; i < 200; i++) {
        mat_vach_hieu_chuan_nap();
    }
    KIEM(!mat_vach_hieu_chuan_chot(), "nhận nền tối 900 là nền trắng");
    KIEM(!mat_vach_da_hieu_chuan(), "nền tối mà vẫn báo đã hiệu chuẩn (sẽ phanh bậy cả lượt)");
}

static void test_hieu_chuan_truot(void)
{
    mat_vach_khoi_dong();
    gia_lap_adc_phai = 4095U;                    /* mắt phải hỏng kiểu khác: kẹt mức cao */
    mat_vach_ghi_xoa();
    for (int i = 0; i < 100; i++) {              /* trượt mắt trái từ nền trắng qua vạch đen */
        gia_lap_adc_trai = (uint16_t)(i < 50 ? 3000 : 400);
        mat_vach_ghi_nap();
    }
    KIEM(mat_vach_ghi_chot(), "hiệu chuẩn trượt thất bại vì mắt phải kẹt");
    KIEM(mat_vach_nguong() > 400U && mat_vach_nguong() < 3000U, "ngưỡng %u không nằm giữa vạch và nền",
         mat_vach_nguong());
    KIEM(mat_vach_da_hieu_chuan(), "hiệu chuẩn trượt xong mà vẫn báo chưa");
}

static void test_phan_xa_khi_cham_vach(void)
{
    float vt = 0.0f, vp = 0.0f;
    bool da_phanh = false, da_xoay_phai = false, xoay_sai = false;

    /* Mắt phải hỏng đọc 0 suốt 2 giây, mắt trái trên nền: lớp an toàn không được làm gì. */
    an_toan_dat_lai();
    an_toan_bat(true, false);
    gia_lap_adc_trai = 3000U;
    gia_lap_adc_phai = 0U;
    for (int t = 0; t < 2000; t++) {
        nhip();
        KIEM(an_toan_lenh(&vt, &vp) == AT_LENH_KHONG, "phanh bậy ở ms %d do mắt phải hỏng", t);
        if (s_hong) {
            return;
        }
    }

    /* Mắt trái chạm vạch rồi rời vạch: phanh, lùi, rồi xoay phải. */
    gia_lap_adc_trai = 300U;
    for (int t = 0; t < 1500; t++) {
        if (t == 20) {
            gia_lap_adc_trai = 3000U;            /* đã lùi ra khỏi vạch */
        }
        nhip();
        lenh_an_toan_t l = an_toan_lenh(&vt, &vp);
        if (l == AT_LENH_PHANH) {
            da_phanh = true;
        }
        if (l == AT_LENH_VAN_TOC && vt > 0.0f && vp < 0.0f) {
            da_xoay_phai = true;
        }
        if (l == AT_LENH_VAN_TOC && vt < 0.0f && vp > 0.0f) {
            xoay_sai = true;
        }
    }
    KIEM(da_phanh, "mắt trái chạm vạch mà không phanh");
    KIEM(da_xoay_phai, "chạm vạch trái mà không xoay phải vào trong sân");
    KIEM(!xoay_sai, "chạm vạch trái mà lại xoay trái ra ngoài sân");
    KIEM(an_toan_so_lan_vach() == 1U, "đếm %u lần chạm vạch, mong 1", an_toan_so_lan_vach());
    KIEM(an_toan_lenh(&vt, &vp) == AT_LENH_KHONG, "xoay xong không trả bánh cho bộ bám đường");
}

#endif /* !MAT_VACH_PHAI_DUNG_DUOC */

#if MAT_VACH_PHAI_DUNG_DUOC
static void test_hai_mat_doc_vach(void)
{
    mat_vach_khoi_dong();
    gia_lap_adc_trai = 3000U;
    gia_lap_adc_phai = 3000U;
    KIEM(!mat_vach_tren_bang_dinh(VACH_TRAI) && !mat_vach_tren_bang_dinh(VACH_PHAI), "hai mắt trên nền trắng bị tính là vạch");
    gia_lap_adc_phai = 300U;
    KIEM(mat_vach_tren_bang_dinh(VACH_PHAI), "mắt phải trên băng dính đen (300) không thấy vạch");
    KIEM(!mat_vach_tren_bang_dinh(VACH_TRAI), "mắt phải chạm vạch mà mắt trái cũng báo vạch");
}

static void test_hai_mat_hieu_chuan(void)
{
    /* Nền: ngưỡng 40% của mắt tối hơn. */
    mat_vach_khoi_dong();
    gia_lap_adc_trai = 3000U;
    gia_lap_adc_phai = 2800U;
    mat_vach_hieu_chuan_xoa();
    for (int i = 0; i < 200; i++) {
        mat_vach_hieu_chuan_nap();
    }
    KIEM(mat_vach_hieu_chuan_chot(), "hiệu chuẩn nền hai mắt thất bại");
    KIEM(mat_vach_nguong() == 1120U, "ngưỡng %u, mong 1120 (40%% của mắt tối hơn 2800)", mat_vach_nguong());
    /* Một mắt nằm trên vạch lúc hiệu chuẩn: không nhận (đặt xe lên nền trắng rồi làm lại). */
    mat_vach_khoi_dong();
    gia_lap_adc_phai = 300U;
    mat_vach_hieu_chuan_xoa();
    for (int i = 0; i < 200; i++) {
        mat_vach_hieu_chuan_nap();
    }
    KIEM(!mat_vach_hieu_chuan_chot(), "nhận hiệu chuẩn khi mắt phải đang trên vạch");
    /* Trượt: cả hai mắt cùng qua vạch. */
    mat_vach_khoi_dong();
    mat_vach_ghi_xoa();
    for (int i = 0; i < 100; i++) {
        gia_lap_adc_trai = (uint16_t)(i < 50 ? 3000 : 400);
        gia_lap_adc_phai = (uint16_t)(i < 40 || i >= 90 ? 2800 : 350);
        mat_vach_ghi_nap();
    }
    KIEM(mat_vach_ghi_chot(), "hiệu chuẩn trượt hai mắt thất bại");
    KIEM(mat_vach_nguong() > 400U && mat_vach_nguong() < 2800U, "ngưỡng %u không nằm giữa vạch và nền", mat_vach_nguong());
}

static void test_hai_mat_phan_xa(void)
{
    float vt = 0.0f, vp = 0.0f;
    bool da_phanh = false, da_xoay_trai = false, xoay_sai = false;

    /* Mắt phải chạm vạch rồi rời vạch: phanh, lùi, rồi xoay TRÁI (ra xa vạch bên phải). */
    an_toan_dat_lai();
    an_toan_bat(true, false);
    gia_lap_adc_trai = 3000U;
    gia_lap_adc_phai = 300U;
    for (int t = 0; t < 1500; t++) {
        if (t == 20) {
            gia_lap_adc_phai = 3000U;
        }
        nhip();
        lenh_an_toan_t l = an_toan_lenh(&vt, &vp);
        if (l == AT_LENH_PHANH) {
            da_phanh = true;
        }
        if (l == AT_LENH_VAN_TOC && vt < 0.0f && vp > 0.0f) {
            da_xoay_trai = true;
        }
        if (l == AT_LENH_VAN_TOC && vt > 0.0f && vp < 0.0f) {
            xoay_sai = true;
        }
    }
    KIEM(da_phanh, "mắt phải chạm vạch mà không phanh");
    KIEM(da_xoay_trai, "chạm vạch phải mà không xoay trái vào trong");
    KIEM(!xoay_sai, "chạm vạch phải mà lại xoay phải ra ngoài");
    KIEM(an_toan_lenh(&vt, &vp) == AT_LENH_KHONG, "xoay xong không trả bánh cho bộ bám đường");
}
#endif

int main(void)
{
#if MAT_VACH_PHAI_DUNG_DUOC
    test_hai_mat_doc_vach();
    test_hai_mat_hieu_chuan();
    test_hai_mat_phan_xa();
#else
    test_mat_phai_bi_bo_qua();
    test_hieu_chuan_nen();
    test_hieu_chuan_truot();
    test_phan_xa_khi_cham_vach();
#endif
    printf("test_mat_vach: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
