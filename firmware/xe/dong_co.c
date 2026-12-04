/******************************************************************************
 * dong_co.c - ĐỘNG CƠ: driver cầu H DRV8833
 * Tiến / lùi / phanh / thả trôi 2 động cơ N20.
 * Lưu ý: trên mạch thật, kênh "trái" lại nối bánh phải, nên hàm dong_co_dat() đảo kênh.
 * Gộp từ các file gốc: drivers/drv8833.c
 ******************************************************************************/


#include "xe.h"

/* ===================================================================== */
/* Driver DRV8833  (file gốc: drivers/drv8833.c) */
/* ===================================================================== */

/* Khởi tạo driver: thả trôi 2 động cơ và cho driver ngủ. */
void dong_co_khoi_dong(void)
{
    dong_co_tha_troi();
    dong_co_bat(false);
}

/* Bật/tắt driver động cơ (chân nSLEEP). */
void dong_co_bat(bool on) { chip_dong_co_ngu(on); }

/* Chế độ giảm dòng chậm (lái/phanh) giữ tốc độ gần tuyến tính theo độ rộng xung: một
 * chân giữ mức cao, chân kia nhận PWM đảo. */
/* Tính 2 chân PWM cho 1 động cơ theo kiểu slow decay. */
static void kenh(float do_rong_xung, uint16_t *chan_a, uint16_t *chan_b)
{
    if (do_rong_xung > 1.0f) {
        do_rong_xung = 1.0f;
    } else if (do_rong_xung < -1.0f) {
        do_rong_xung = -1.0f;
    }
    uint16_t tat = (uint16_t)((1.0f - (do_rong_xung < 0.0f ? -do_rong_xung : do_rong_xung)) * (float)CHIP_PWM_TOI_DA);
    if (do_rong_xung >= 0.0f) {
        *chan_a = CHIP_PWM_TOI_DA;
        *chan_b = tat;
    } else {
        *chan_a = tat;
        *chan_b = CHIP_PWM_TOI_DA;
    }
}

/* Đặt tốc độ 2 bánh theo duty -1..+1 (dương = tiến); tự đảo kênh trái/phải cho đúng xe thật. */
void dong_co_dat(float trai, float phai)
{
    uint16_t chan1, chan2, chan3, chan4;
    kenh(phai * (float)DONG_CO_TRAI_DAU, &chan1, &chan2);   /* hai kênh bị nối chéo, xem cau_hinh.h */
    kenh(trai * (float)DONG_CO_PHAI_DAU, &chan3, &chan4);
    chip_pwm_dat(chan1, chan2, chan3, chan4);
}

/* Phanh: chập 2 đầu cuộn dây cả 2 động cơ (gọi được trong ngắt). */
void dong_co_phanh(void) { chip_pwm_dat(CHIP_PWM_TOI_DA, CHIP_PWM_TOI_DA, CHIP_PWM_TOI_DA, CHIP_PWM_TOI_DA); }
/* Thả trôi: ngắt điện 2 động cơ. */
void dong_co_tha_troi(void) { chip_pwm_dat(0, 0, 0, 0); }
