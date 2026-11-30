/* Test trên máy tính cho phần ToF của lớp an toàn (an_toan.c, code thật).
 *
 * 29/11/2026, xe thật: ToF trước trái đọc 107-112 mm, ngay ngưỡng vật lạ 110 mm. Cờ "bị chặn"
 * bật tắt liên tục, mỗi lần bật lại đếm lại 1,5 s từ đầu, nên xe đứng im 6 phút trong RUN:
 * không lùi, không tìm đường khác, không vào RECOVERY. Các bài dưới giữ cho chuyện đó không
 * lặp lại, và giữ cách cũ ở các trường hợp bình thường.
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_an_toan
 */
#include <stdio.h>

#include "xe.h"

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

#define MAU_TOF_MS 4U       /* ~230 mẫu ToF mỗi giây cho cả 4 con, như dòng $L trên xe */

typedef struct {
    bool lui;               /* đã có lúc lùi (AT_TOF_LUI) */
    bool bo_cuoc;           /* đã bỏ cuộc (máy trạng thái sẽ tìm đường khác / RECOVERY) */
    uint32_t bo_cuoc_ms;
} ket_qua_t;

static void bat_dau(void)
{
    an_toan_khoi_dong();
    an_toan_bat(false, true);                /* mắt vạch tắt, ToF bật: như lượt chạy theo map hôm nay */
}

/* Một mẫu ToF: cờ vật lạ của ToF trước trái, rồi đưa 4 số đo vào lớp an toàn (như cam_bien.c). */
static void mau_tof(bool vat_la, uint16_t truoc_trai_mm)
{
    const uint16_t d[SO_TOF] = { TOF_NGOAI_TAM, truoc_trai_mm, 300U, TOF_NGOAI_TAM };
    an_toan_tof_vat_la(1U, vat_la);
    an_toan_cap_nhat_tof(d, SO_TOF);
}

/* Chạy ms nhịp 1 kHz; mỗi MAU_TOF_MS một mẫu ToF với cờ vật lạ do ham_co(mẫu thứ k) quyết định. */
static ket_qua_t chay(uint32_t ms, bool (*ham_co)(uint32_t k), uint16_t truoc_trai_mm)
{
    ket_qua_t kq = { false, false, 0U };
    uint32_t k = 0U;
    for (uint32_t t = 0U; t < ms; t++) {
        if (t % MAU_TOF_MS == 0U) {
            mau_tof(ham_co(k++), truoc_trai_mm);
        }
        an_toan_nhip_1khz(false, false);
        float vt = 0.0f, vp = 0.0f;
        if (an_toan_lenh(&vt, &vp) == AT_LENH_VAN_TOC && vt < 0.0f && vp < 0.0f) {
            kq.lui = true;
        }
        if (!kq.bo_cuoc && an_toan_tof_bo_cuoc()) {
            kq.bo_cuoc = true;
            kq.bo_cuoc_ms = t;
        }
    }
    return kq;
}

/* Số đo dao động quanh 110 mm: hai mẫu dưới ngưỡng (đủ TOF_DUNG_SO_MAU), một mẫu trên. */
static bool co_rung(uint32_t k) { return k % 3U != 2U; }
static bool co_luon(uint32_t k) { (void)k; return true; }
static bool co_khong(uint32_t k) { (void)k; return false; }

static void test_rung_quanh_nguong_khong_dung_mai(void)
{
    bat_dau();
    ket_qua_t kq = chay(12000U, co_rung, 108U);
    KIEM(kq.lui, "số đo dao động quanh ngưỡng: xe không lùi lần nào trong 12 s (đứng im mãi)");
    KIEM(kq.bo_cuoc, "số đo dao động quanh ngưỡng: lớp an toàn không bỏ cuộc trong 12 s, máy trạng thái"
                     " không bao giờ tìm đường khác hay vào RECOVERY");
}

static void test_chan_lien_tuc_nhu_cu(void)
{
    /* Bị chặn liên tục: 4 lần chờ 1,5 s và 3 lần lùi 150 ms rồi bỏ cuộc, như trước. */
    bat_dau();
    ket_qua_t kq = chay(8000U, co_luon, 108U);
    uint32_t mong = 4U * AT_TOF_CHAN_MS + 3U * AT_LUI_MS;
    KIEM(kq.lui && kq.bo_cuoc, "bị chặn liên tục mà không lùi / không bỏ cuộc");
    KIEM(kq.bo_cuoc_ms + 50U >= mong && kq.bo_cuoc_ms <= mong + 50U, "bỏ cuộc lúc %lu ms, mong ~%lu ms",
         (unsigned long)kq.bo_cuoc_ms, (unsigned long)mong);
}

static void test_thong_du_lau_thi_dem_lai(void)
{
    /* Chặn 2/3 thời gian chờ, thông hẳn lâu hơn AT_TOF_THONG_MS, chặn lại 2/3: mỗi lần chặn đều ngắn hơn
     * AT_TOF_CHAN_MS nên không lùi. */
    bat_dau();
    ket_qua_t a = chay(AT_TOF_CHAN_MS * 2U / 3U, co_luon, 108U);
    ket_qua_t b = chay(AT_TOF_THONG_MS + 200U, co_khong, 300U);
    ket_qua_t c = chay(AT_TOF_CHAN_MS * 2U / 3U, co_luon, 108U);
    KIEM(!a.lui && !b.lui && !c.lui, "hai lần chặn ngắn cách nhau một lúc thông hẳn mà xe đã lùi");
    KIEM(!c.bo_cuoc, "hai lần chặn ngắn mà đã bỏ cuộc");
}

static void test_thong_han_thi_chay_tiep(void)
{
    bat_dau();
    (void)chay(AT_TOF_CHAN_MS / 2U, co_luon, 108U);   /* ngắn hơn thời gian chờ: chưa tới lúc lùi */
    KIEM(an_toan_dang_giu_banh(), "vật lạ ở 108 mm mà không giữ bánh");
    (void)chay(100U, co_khong, 300U);
    KIEM(!an_toan_dang_giu_banh(), "vật đã đi mà lớp an toàn vẫn giữ bánh");
}

static void test_hai_mat_vach_khong_lap_vo_han(void)
{
    /* Đâm vuông góc vào vạch (cả hai mắt cùng thấy vạch): phải bỏ cuộc sau AT_VACH_SO_LAN_THU lần lùi,
     * không lặp tiến-lùi vô hạn. */
    an_toan_khoi_dong();
    an_toan_bat(true, false);
    for (uint32_t t = 0U; t < 4000U && !an_toan_vach_bo_cuoc(); t++) {
        an_toan_nhip_1khz(true, true);
    }
    KIEM(an_toan_vach_bo_cuoc(), "đâm vuông góc vạch (2 mắt) không vào AT_VACH_BO_CUOC");
}

int main(void)
{
    test_rung_quanh_nguong_khong_dung_mai();
    test_chan_lien_tuc_nhu_cu();
    test_thong_du_lau_thi_dem_lai();
    test_thong_han_thi_chay_tiep();
    test_hai_mat_vach_khong_lap_vo_han();
    printf("test_an_toan: %d đạt, %d hỏng\n", s_dat, s_hong);
    return s_hong ? 1 : 0;
}
