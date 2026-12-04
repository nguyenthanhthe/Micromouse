/* Tầng chip GIẢ cho các bài test chạy trên máy tính.
 * Mọi hàm chip_* trong phan_cung.c đều có bản giả ở đây: không làm gì,
 * trả về 0/false. Test cần giá trị khác thì tự đặt trong file test.
 * Sinh một lần từ phần PHẦN CỨNG CHIP của xe/xe.h; thêm hàm chip_ mới thì thêm ở đây.
 * Ba hàm "goi_lai" (gọi lại từ ngắt) không có ở đây vì code thật tự định nghĩa. */
#include "xe.h"

void     chip_khoi_dong(void) {}
bool     chip_dung_thach_anh(void) { return false; }
uint32_t chip_mili_giay(void) { return 0; }
uint32_t chip_micro_giay(void) { return 0; }
void     chip_cho_ms(uint32_t ms) { (void)ms; }
void     chip_watchdog_bat(void) {}
void     chip_watchdog_cho_an(void) {}
bool     chip_flash_ghi(uint8_t o_luu, uint32_t ma_nhan_dang, uint32_t dem, uint32_t crc, const void *du_lieu, uint32_t so_byte) { (void)o_luu; (void)ma_nhan_dang; (void)dem; (void)crc; (void)du_lieu; (void)so_byte; return false; }
const uint32_t *chip_flash_doc(uint8_t o_luu) { (void)o_luu; return 0; }
const char *chip_lay_ly_do_reset(void) { return "HOST"; }
void chip_led_dat(bool on) { (void)on; }
void chip_led_do_vach_bat(bool on) { (void)on; }
bool chip_nut_chay_dang_bam(void) { return false; }
bool chip_nut_che_do_dang_bam(void) { return false; }
void chip_dong_co_ngu(bool dang_thuc) { (void)dang_thuc; }
void chip_xshut_ghi(uint8_t chi_so, bool cao) { (void)chi_so; (void)cao; }
void chip_pwm_khoi_dong(void) {}
void chip_pwm_dat(uint16_t chan1, uint16_t chan2, uint16_t chan3, uint16_t chan4) { (void)chan1; (void)chan2; (void)chan3; (void)chan4; }
void    chip_encoder_khoi_dong(void) {}
int16_t chip_encoder_trai_tang(void) { return 0; }
int16_t chip_encoder_phai_tang(void) { return 0; }
void     chip_adc_khoi_dong(void) {}
/* Test tự đặt số ADC giả của hai mắt dò vạch (0..4095; nền trắng đọc cao). */
uint16_t gia_lap_adc_trai = 3000U, gia_lap_adc_phai = 3000U;
uint16_t chip_adc_vach_trai(void) { return gia_lap_adc_trai; }
uint16_t chip_adc_vach_phai(void) { return gia_lap_adc_phai; }
uint16_t chip_adc_pin(void) { return 0; }
void     chip_adc_canh_gac_nguong(uint16_t thap, uint16_t cao) { (void)thap; (void)cao; }
void     chip_adc_canh_gac_ngat(bool bat) { (void)bat; }
void chip_i2c_khoi_dong(void) {}
bool chip_i2c_ghi(uint8_t dia_chi_7bit, uint8_t thanh_ghi, const uint8_t *du_lieu, uint16_t do_dai) { (void)dia_chi_7bit; (void)thanh_ghi; (void)du_lieu; (void)do_dai; return false; }
bool chip_i2c_doc(uint8_t dia_chi_7bit, uint8_t thanh_ghi, uint8_t *du_lieu, uint16_t do_dai) { (void)dia_chi_7bit; (void)thanh_ghi; (void)du_lieu; (void)do_dai; return false; }
uint32_t chip_i2c_so_loi(void) { return 0; }
uint32_t chip_i2c_ban_us(void) { return 0; }
void   chip_uart_khoi_dong(uint32_t toc_do_baud) { (void)toc_do_baud; }
int    chip_uart_lay_ky_tu(void) { return -1; }
/* Test muốn xem xe gửi gì qua Bluetooth thì gán hàm của mình vào móc này. */
size_t (*gia_lap_uart_ghi)(const void *du_lieu, size_t do_dai);
size_t chip_uart_ghi(const void *du_lieu, size_t do_dai) { return gia_lap_uart_ghi ? gia_lap_uart_ghi(du_lieu, do_dai) : do_dai; }
uint32_t chip_uart_so_byte_bo(void) { return 0; }
void chip_ngat_1khz_bat(void) {}
bool chip_ngat_1khz_qua_gio(void) { return false; }
