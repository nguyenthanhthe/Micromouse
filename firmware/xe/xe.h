/******************************************************************************
 * xe.h - KHAI BÁO CHUNG CHO TOÀN BỘ FIRMWARE XE MICROMOUSE
 * Mọi file .c chỉ cần #include "xe.h" là gọi được mọi hàm bên dưới.
 * File này gộp 24 file .h của code chính; mỗi phần ghi rõ file gốc tương ứng.
 * Muốn biết một khối làm được gì: đọc phần tương ứng ở đây trước, rồi mới mở file .c.
 ******************************************************************************/
#ifndef XE_H
#define XE_H

#include "cau_hinh.h"   /* mọi hằng số cấu hình xe */

/* ===================================================================== */
/* PHẦN CỨNG CHIP (clock, chân, timer, ADC, I2C, UART, flash)  (file gốc: bsp/bsp.h) */
/* ===================================================================== */

/* Tầng chip cho bo mạch Mircomouse (STM32F411CEU6 Black Pill V3.1). Bảng chân:
 * docs/GPIO_MAP.md. */
#ifndef PHAN_CUNG_H
#define PHAN_CUNG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Các bài test chạy trên máy tính (firmware/xe/kiem_thu/test_*.c) biên dịch với
 * -DCHAY_TREN_MAY_TINH: máy tính không có thư viện ST, và chỉ phan_cung.c
 * mới thật sự dùng nó. */
#ifndef CHAY_TREN_MAY_TINH
#include "stm32f4xx_hal.h"
#endif

/* ---- hệ thống / thời gian -------------------------------------------------- */
void     chip_khoi_dong(void);              /* xung nhịp, GPIO, timer, ADC, I2C, USART */
/* Trả về true nếu chip đang chạy bằng thạch anh ngoài 25 MHz (false = đang dùng dao động RC dự phòng). */
bool     chip_dung_thach_anh(void);      /* false: đang chạy bằng dao động RC dự phòng */
/* Số mili giây kể từ lúc bật nguồn. */
uint32_t chip_mili_giay(void);
/* Số micro giây kể từ lúc bật nguồn (đọc thẳng bộ đếm TIM5). */
uint32_t chip_micro_giay(void);            /* chạy liên tục, quay vòng sau ~71 phút */
/* Đứng chờ một số mili giây (chỉ dùng lúc khởi động, cấm dùng trong ngắt). */
void     chip_cho_ms(uint32_t ms);
/* Bật watchdog: chương trình treo quá ~200 ms thì chip tự reset. */
void     chip_watchdog_bat(void);        /* watchdog độc lập ~200 ms */
/* "Cho watchdog ăn": nạp lại bộ đếm 200 ms, gọi đều trong vòng lặp chính. */
void     chip_watchdog_cho_an(void);
/* Đường lái mẫu ở sector flash 7, tham số ở sector 6. Ghi flash làm đứng CPU và mọi
 * ngắt 1-2 s, nên phải phanh bánh trước. du_lieu = NULL thì chỉ xoá. */
#define CHIP_LUU_DUONG_DI   0U
#define CHIP_LUU_THAM_SO 1U
/* Xoá rồi ghi một vùng lưu trong flash (chip đứng ~1-2 s, chỉ gọi khi xe đứng yên). */
bool     chip_flash_ghi(uint8_t o_luu, uint32_t ma_nhan_dang, uint32_t dem, uint32_t crc, const void *du_lieu, uint32_t so_byte);
/* Đọc vùng lưu trong flash (sector 6 = tham số, sector 7 = đường lái mẫu). */
const uint32_t *chip_flash_doc(uint8_t o_luu);    /* { mã nhận dạng, số lượng, crc, dữ liệu... } */
/* Lý do lần khởi động này: IWDG (treo), POWER-ON (mất nguồn), SOFT, NRST... */
const char *chip_lay_ly_do_reset(void); /* lý do khởi động lại; xoá cờ, chỉ gọi một lần */

#ifdef CHAY_TREN_MAY_TINH
/* Bản giả cho test trên máy tính: không có bộ đếm chu kỳ, không có ngắt. */
static inline uint32_t chip_so_chu_ky(void) { return 0U; }
static inline uint32_t chip_chu_ky_moi_us(void) { return 100U; }
static inline uint32_t chip_ngat_tam_tat(void) { return 0U; }
static inline void chip_ngat_khoi_phuc(uint32_t primask) { (void)primask; }
#else
/* Bộ đếm chu kỳ DWT (xung lõi 100 MHz): để đo thời gian vòng lặp. */
static inline uint32_t chip_so_chu_ky(void) { return DWT->CYCCNT; }
static inline uint32_t chip_chu_ky_moi_us(void) { return SystemCoreClock / 1000000U; }

/* Vùng tắt ngắt lồng nhau được: tắt mọi ngắt, rồi trả PRIMASK về như cũ (nên gọi an
 * toàn cả từ code đã tắt ngắt sẵn). */
static inline uint32_t chip_ngat_tam_tat(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}
static inline void chip_ngat_khoi_phuc(uint32_t primask) { __set_PRIMASK(primask); }
#endif

/* ---- GPIO ------------------------------------------------------------------- */
/* Bật/tắt LED trạng thái PB10 (LED sáng khi chân ở mức 0). */
void chip_led_dat(bool on);
/* Bật/tắt LED hồng ngoại của 2 mắt dò vạch (chân PA8). */
void chip_led_do_vach_bat(bool on);    /* PA8: cực cổng Q2, bật LED hồng ngoại của mắt dò vạch */
/* Nút SW4 (PA15) đang bấm? Luôn trả false vì chân này bị chập GND trên mạch. */
bool chip_nut_chay_dang_bam(void);        /* mức thô, trên chân là tích cực mức thấp */
/* Nút SW3 (PB5) đang bấm? (bấm = mức 0). */
bool chip_nut_che_do_dang_bam(void);
/* Đánh thức (true) hoặc cho ngủ (false) driver động cơ qua chân nSLEEP PA5. */
void chip_dong_co_ngu(bool dang_thuc);     /* chân nSLEEP của DRV8833 */
/* Bật/tắt nguồn một cảm biến ToF qua chân XSHUT (0..3 = PB12..PB15). */
void chip_xshut_ghi(uint8_t chi_so, bool cao);   /* chỉ số 0..3 = XSHUT_1..4 */
/* Hàm được gọi khi IMU báo có mẫu mới (ngắt chân PC13). */
void chip_imu_ngat_goi_lai(void);      /* hàm yếu (weak); sườn lên của MPU_INT (trong ngắt) */

/* ---- PWM động cơ: TIM2 kênh 1..4, 20 kHz --------------------------------- */
#define CHIP_PWM_TOI_DA 5000U
/* Cấu hình TIM2 phát 4 kênh PWM 20 kHz cho driver động cơ (PA0..PA3). */
void chip_pwm_khoi_dong(void);
/* Ghi độ rộng xung 4 kênh PWM (0..5000 = 0..100%). */
void chip_pwm_dat(uint16_t chan1, uint16_t chan2, uint16_t chan3, uint16_t chan4);

/* ---- encoder: TIM3 (trái), TIM4 (phải) ----------------------------------- */
void    chip_encoder_khoi_dong(void);
/* Số xung encoder TIM3 kể từ lần đọc trước (có dấu, tự xử lý tràn bộ đếm). */
int16_t chip_encoder_trai_tang(void);  /* số xung kể từ lần gọi trước */
/* Số xung encoder TIM4 kể từ lần đọc trước (có dấu, tự xử lý tràn bộ đếm). */
int16_t chip_encoder_phai_tang(void);

/* ---- ADC1: mắt dò vạch (nhóm chèn, có canh gác) + pin (nhóm thường) ------- */
void     chip_adc_khoi_dong(void);
/* Giá trị ADC thô của mắt dò vạch trái (PB0). */
uint16_t chip_adc_vach_trai(void);
/* Giá trị ADC thô của mắt dò vạch phải (PB1). */
uint16_t chip_adc_vach_phai(void);
/* Giá trị ADC thô của chân đo pin PA4. */
uint16_t chip_adc_pin(void);
/* Đặt ngưỡng cho bộ giám sát ADC: vượt ngưỡng (chạm vạch) thì báo ngắt. */
void     chip_adc_canh_gac_nguong(uint16_t thap, uint16_t cao);
/* Bật/tắt ngắt chạm vạch của bộ giám sát ADC. */
void     chip_adc_canh_gac_ngat(bool bat);
/* Hàm được gọi ngay trong ngắt khi mắt dò chạm vạch. */
void     chip_adc_canh_gac_goi_lai(void);  /* hàm yếu (weak); một mẫu vạch vừa ra khỏi cửa sổ (trong ngắt) */

/* ---- I2C1, 400 kHz ---------------------------------------------------------- */
/* Cấu hình bus I2C1 400 kHz (PB8 SCL, PB9 SDA) cho ToF và IMU. */
void chip_i2c_khoi_dong(void);
/* Ghi nhiều byte vào một thanh ghi của thiết bị I2C (có giới hạn thời gian chờ). */
bool chip_i2c_ghi(uint8_t dia_chi_7bit, uint8_t thanh_ghi, const uint8_t *du_lieu, uint16_t do_dai);
/* Đọc nhiều byte từ một thanh ghi của thiết bị I2C (có giới hạn thời gian chờ). */
bool chip_i2c_doc(uint8_t dia_chi_7bit, uint8_t thanh_ghi, uint8_t *du_lieu, uint16_t do_dai);
/* Tổng số lần giao dịch I2C bị lỗi từ lúc bật. */
uint32_t chip_i2c_so_loi(void);
/* Tổng thời gian bus I2C bận (để tính tải bus). */
uint32_t chip_i2c_ban_us(void);       /* tổng thời gian đã nằm trong các lần truyền */

/* ---- USART1 (HM-10) --------------------------------------------------------- */
void   chip_uart_khoi_dong(uint32_t toc_do_baud);
/* Lấy 1 byte đã nhận (trả -1 nếu chưa có gì). */
int    chip_uart_lay_ky_tu(void);                         /* -1 khi rỗng */
/* Đẩy dữ liệu vào bộ đệm gửi; ngắt UART tự gửi dần (đệm đầy thì bỏ byte, không chờ). */
size_t chip_uart_ghi(const void *du_lieu, size_t do_dai); /* không chờ, tràn thì bỏ */
/* Số byte phải bỏ vì bộ đệm gửi đầy. */
uint32_t chip_uart_so_byte_bo(void);                 /* số byte bị bỏ vì bộ đệm gửi đầy */

/* ---- nhịp điều khiển 1 kHz (TIM10) ---------------------------------------- */
void chip_ngat_1khz_bat(void);
/* Hàm được gọi trong mỗi ngắt 1 kHz (phần thân nằm ở dieu_khien.c). */
void chip_ngat_1khz_goi_lai(void);  /* hàm yếu (weak); được gọi từ ngắt timer */
/* Ngắt 1 kHz có chạy quá 1 ms không (nhịp kế tiếp đã bị trễ). */
bool chip_ngat_1khz_qua_gio(void);   /* nhịp kế tiếp đã đang chờ */

#endif

/* ===================================================================== */
/* ĐỘNG CƠ (driver DRV8833)  (file gốc: drivers/drv8833.h) */
/* ===================================================================== */

/* Cầu H kép DRV8833 trên TIM2 kênh 1..4 (IN1..IN4), nSLEEP ở PA5. */
#ifndef DONG_CO_H
#define DONG_CO_H

#include <stdbool.h>

void dong_co_khoi_dong(void);              /* đang ngủ, ngõ ra thả trôi */
/* Bật/tắt driver động cơ (chân nSLEEP). */
void dong_co_bat(bool on);         /* nSLEEP */
/* Đặt tốc độ 2 bánh theo duty -1..+1 (dương = tiến); tự đảo kênh trái/phải cho đúng xe thật. */
void dong_co_dat(float trai, float phai);   /* độ rộng xung -1..+1, lái kiểu giảm dòng chậm */
/* Phanh: chập 2 đầu cuộn dây cả 2 động cơ (gọi được trong ngắt). */
void dong_co_phanh(void);             /* đoản mạch cả hai cuộn dây; an toàn khi gọi trong ngắt */
/* Thả trôi: ngắt điện 2 động cơ. */
void dong_co_tha_troi(void);

#endif

/* ===================================================================== */
/* CẢM BIẾN LASER ToF VL53L0X  (file gốc: drivers/vl53l0x.h) */
/* ===================================================================== */

/* Cảm biến khoảng cách thời gian bay VL53L0X (driver mức thanh ghi, chế độ đo liên tục). */
#ifndef TOF_H
#define TOF_H

#include <stdbool.h>
#include <stdint.h>

#define TOF_DIA_CHI_MAC_DINH 0x29U
#define TOF_NGOAI_TAM 0xFFFFU

typedef struct {
    uint8_t dia_chi;            /* 7 bit */
    uint8_t bien_dung;
    bool    co_mat;
} cam_bien_tof_t;

/* Khởi động một cảm biến vừa được thả chân XSHUT (nên nó trả lời ở 0x29), dời nó sang
 * dia_chi_moi rồi bắt đầu đo nối tiếp liên tục. */
bool tof_khoi_dong(cam_bien_tof_t *thiet_bi, uint8_t dia_chi_moi, uint32_t ngan_sach_thoi_gian_us);

/* Không chờ: true khi vừa đọc được một số đo mới. *khoang_cach_mm bằng TOF_NGOAI_TAM
 * khi cảm biến không thấy vật. */
/* Hỏi cảm biến ToF đã có số đo mới chưa; có thì trả khoảng cách mm (0xFFFF = không thấy vật). */
bool tof_doc(cam_bien_tof_t *thiet_bi, uint16_t *khoang_cach_mm);

#endif

/* ===================================================================== */
/* CON QUAY / GIA TỐC MPU-6050  (file gốc: drivers/mpu6050.h) */
/* ===================================================================== */

/* MPU-6050 ở 0x68: tốc độ quay để tính hướng, gia tốc kế để phát hiện nhấc xe. */
#ifndef IMU_H
#define IMU_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float gyro_z_rads;      /* đã trừ độ lệch, dấu theo IMU_GYRO_Z_DAU */
    float gia_toc_g[3];
} mau_imu_t;

/* Khởi động IMU MPU-6050: gyro ±500 °/s, gia tốc ±4 g, 500 mẫu/giây. */
bool imu_khoi_dong(void);                    /* xuất 500 Hz, +-500 độ/s, +-4 g */
/* Đọc 1 mẫu IMU: tốc độ quay và gia tốc 3 trục. */
bool imu_doc(mau_imu_t *ra);

/* Độ lệch gyro: nạp mọi mẫu khi xe đứng yên. Các mẫu được gom thành cửa sổ nửa giây;
 * chỉ giữ cửa sổ nào xe thật sự đứng yên. Giá trị ước lượng chỉ dùng các cửa sổ đã đủ,
 * nên cú giật khi ngón tay bấm nút xuất phát không làm hỏng nó. */
/* Bắt đầu học lại độ lệch gyro (xe phải đứng yên). */
void  imu_do_lech_hoc_lai(void);
/* Đưa 1 mẫu gyro vào bộ học độ lệch. */
void  imu_do_lech_nap(void);              /* dùng mẫu đọc gần nhất */
/* Đã học xong độ lệch gyro chưa. */
bool  imu_do_lech_san_sang(void);             /* ít nhất 2 s dữ liệu yên tĩnh */
/* Độ lệch gyro đã học (°/s). */
float imu_do_lech_dps(void);
/* Số mẫu đã dùng để học độ lệch. */
uint16_t imu_do_lech_so_mau(void);        /* số mẫu đã nạp kể từ lần học lại gần nhất */

#endif

/* ===================================================================== */
/* MẮT DÒ VẠCH ITR1502  (file gốc: drivers/itr1502.h) */
/* ===================================================================== */

/* Hai cảm biến quang phản xạ dán bề mặt ITR1502SR40A úp xuống sàn (ADC1 IN8 trái, IN9
 * phải). Khoảng cách tới sàn tốt nhất: 4,0 mm (dùng được 1,0 .. 6,0 mm). LED hồng
 * ngoại cấp điện qua PA8 (LINE_LED_EN -> N-MOSFET Q2). */
#ifndef MAT_VACH_H
#define MAT_VACH_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { VACH_TRAI = 0, VACH_PHAI = 1 } ben_vach_t;

/* Khởi tạo 2 mắt dò vạch với ngưỡng mặc định. */
void     mat_vach_khoi_dong(void);
/* Giá trị ADC thô của một mắt dò vạch. */
uint16_t mat_vach_tho(ben_vach_t ben);
/* Mắt dò này đang ở trên vạch đen không (so với ngưỡng). */
bool     mat_vach_tren_bang_dinh(ben_vach_t ben);   /* so một mẫu với ngưỡng */
/* Ngưỡng phân biệt sàn trắng / vạch đen đang dùng. */
uint16_t mat_vach_nguong(void);
/* true khi ngưỡng đã học từ nền thật (hiệu chuẩn thành công ít nhất một lần). */
bool     mat_vach_da_hieu_chuan(void);

/* Hiệu chuẩn nền bằng trung bình trượt trong pha trước xuất phát. Gọi hàm nạp đều đặn
 * khi xe trên nền trắng; hàm chốt khoá ngưỡng lại. Trả false khi hai bên trái phải
 * chênh nhau quá nhiều (kiểm tra chiều tín hiệu của cảm biến). */
/* Bắt đầu học độ sáng sàn trắng. */
void mat_vach_hieu_chuan_xoa(void);
/* Đưa 1 mẫu sàn trắng vào bộ học. */
void mat_vach_hieu_chuan_nap(void);
/* Chốt ngưỡng từ các mẫu sàn đã học. */
bool mat_vach_hieu_chuan_chot(void);

/* Ghi tương phản cho hiệu chuẩn tại sân: trong lúc trượt xe qua nền trắng và qua băng
 * dính đen, ghi lại số đo tối nhất và sáng nhất của mỗi mắt. Hàm chốt biến khoảng đó
 * thành ngưỡng và áp cho canh gác ADC. Trả false khi thấy quá ít tương phản - cảm biến
 * quá cao, quá thấp hoặc xe chưa bao giờ đi qua vạch. */
/* Bắt đầu hiệu chuẩn tại chỗ (trượt xe qua trắng và đen). */
void mat_vach_ghi_xoa(void);
/* Ghi nhận mẫu sáng nhất / tối nhất khi trượt xe. */
void mat_vach_ghi_nap(void);
/* Tính ngưỡng từ khoảng sáng-tối vừa trượt qua. */
bool mat_vach_ghi_chot(void);

/* Bật/tắt ngắt canh gác ADC theo ngưỡng vạch. */
/* Bật/tắt ngắt phanh khi chạm vạch. */
void mat_vach_bat_ngat(bool on);

/* Tên bí danh giữ tương thích với cách đặt tên TCRT5000 cũ */
#define tcrt_khoi_dong                mat_vach_khoi_dong
#define tcrt_tho                 mat_vach_tho
#define tcrt_tren_bang_dinh             mat_vach_tren_bang_dinh
#define tcrt_nguong           mat_vach_nguong
#define tcrt_hieu_chuan_xoa   mat_vach_hieu_chuan_xoa
#define tcrt_hieu_chuan_nap    mat_vach_hieu_chuan_nap
#define tcrt_hieu_chuan_chot  mat_vach_hieu_chuan_chot
#define tcrt_bat_ngat             mat_vach_bat_ngat

#endif /* MAT_VACH_H */

/* ===================================================================== */
/* ĐỌC CẢM BIẾN Ở VÒNG LẶP CHÍNH  (file gốc: app/sensor_hub.h) */
/* ===================================================================== */

/* Phục vụ cảm biến trong vòng lặp chính: mọi thứ trên bus I2C cộng với pin. */
#ifndef CAM_BIEN_H
#define CAM_BIEN_H

#include <stdbool.h>
#include <stdint.h>
typedef void (*ham_mau_tof)(uint8_t cam_bien, uint16_t khoang_cach_mm);

/* Khởi động 4 ToF (đổi địa chỉ lần lượt) và IMU. */
void cb_khoi_dong(void);                 /* bật lần lượt XSHUT, khởi động IMU */
/* Gọi liên tục ở vòng lặp chính: đọc ToF, IMU, đo pin (không bao giờ trong ngắt). */
void cb_doc_luan_phien(void);                 /* gọi càng thường xuyên càng tốt */
/* Đăng ký hàm sẽ được gọi mỗi khi có 1 số đo ToF mới. */
void cb_khi_co_mau_tof(ham_mau_tof fn);

/* true: biết chắc xe đang đứng yên -> học độ lệch gyro, giữ nguyên hướng. false: tích
 * phân gyro vào hướng của odometry. */
/* Báo cho bộ học độ lệch biết xe đang đứng yên hay đang chạy. */
void cb_dat_dung_yen(bool dung_yen_tai_cho);

/* IMU có hoạt động không. */
bool     cb_imu_ok(void);
/* Gyro đã học xong độ lệch, dùng được chưa. */
bool     cb_gyro_san_sang(void);
/* Tốc độ quay quanh trục đứng (rad/s), đã trừ độ lệch. */
float    cb_gyro_z(void);            /* tốc độ quay mới nhất, rad/s (0 khi dữ liệu cũ) */
/* Cảm biến ToF nào đang hoạt động (mỗi bit = 1 cảm biến). */
uint8_t  cb_tof_mat_na_co(void);
/* Tổng số mẫu ToF đã đọc. */
uint32_t cb_tof_so_mau(void);       /* số mẫu ToF mới kể từ lúc bật, cả bốn cảm biến */
/* Mảng 4 khoảng cách ToF mới nhất (mm). */
const uint16_t *cb_tof_khoang_cach(void); /* SO_TOF phần tử, 0xFFFF = không có */
/* Điện áp pin đã lọc (V). */
float    cb_pin(void);
/* Điện áp pin lọc nhanh (bắt sụt áp đột ngột). */
float    cb_pin_nhanh(void);         /* EMA nhanh (hằng số thời gian ~57 ms) để cắt khi sụt áp */
/* Có pin cắm không (hay đang chạy bằng nguồn USB / ST-Link). */
bool     cb_co_pin(void);      /* chốt lại một khi đã thấy pin > 5 V */
/* Xe có đang bị nhấc lên / lật nghiêng không. */
bool     cb_bi_nhac(void);         /* nghiêng quá NHAC_XE_NGHIENG_G */
/* Góc nghiêng của xe (độ). */
bool     cb_nghieng_do(float *goc_chuc_do, float *goc_lac_do);   /* false: không có IMU hoặc dữ liệu cũ */

#endif

/* ===================================================================== */
/* BLUETOOTH HM-10  (file gốc: drivers/hm10.h) */
/* ===================================================================== */

/* Cầu BLE Bluetooth HM-10 trên USART1 (UART trong suốt). */
#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include <stddef.h>

void bt_khoi_dong(void);
/* Đọc 1 byte nhận từ Bluetooth (-1 nếu chưa có). */
int  bt_doc(void);                                   /* byte kế tiếp hoặc -1 */
/* Gửi dữ liệu ra Bluetooth. */
void bt_ghi(const char *du_lieu, size_t do_dai);          /* không chờ, tràn thì bỏ */
/* In chữ có định dạng ra Bluetooth (giống printf). */
void bt_in(const char *dinh_dang, ...) __attribute__((format(printf, 1, 2)));

#endif

/* ===================================================================== */
/* IN CHỮ THU GỌN  (file gốc: app/fmt.h) */
/* ===================================================================== */

/* Bản printf thu gọn có giới hạn cho đường truyền telemetry. Hỗ trợ %d %i %u %x %X %c
 * %s %%, cờ '0' tuỳ chọn, độ rộng trường và kiểu độ dài 'l' - đủ mọi thứ firmware cần
 * in. Không số thực, không heap, không cấu trúc reentrancy của newlib: vsnprintf của
 * newlib kéo theo malloc/realloc, bản này giữ chương trình không cấp phát. Chuỗi ra
 * luôn kết thúc bằng NUL; giá trị trả về là độ dài lẽ ra đã ghi, giống snprintf. */
#ifndef IN_CHUOI_H
#define IN_CHUOI_H

#include <stdarg.h>
#include <stddef.h>

/* Bản va_list của in_chuoi. */
int in_chuoi_v(char *bo_dem, size_t kich_thuoc, const char *dinh_dang, va_list ap);
/* printf thu gọn vào bộ đệm (không dùng thư viện lớn). */
int in_chuoi(char *bo_dem, size_t kich_thuoc, const char *dinh_dang, ...) __attribute__((format(printf, 3, 4)));

#endif

/* ===================================================================== */
/* GIAO THỨC LỆNH CHỮ $...*CS  (file gốc: app/link.h) */
/* ===================================================================== */

/* Giao thức lệnh chữ với máy tính qua HM-10 (USART1). Kiểu ASCII giống NMEA, mỗi câu
 * một dòng: $<TAG>[,<trường>...]*<CS>\n, với CS = XOR các byte giữa '$' và '*', viết
 * bằng hai chữ số hex in hoa. Dòng '#' là chữ tự do cho người đọc, không có tổng kiểm.
 * Byte đơn không thuộc dòng '$' nào (W/A/S/D, '?', ...) được chuyển nguyên cho phần
 * lái tay. Dùng ASCII để đọc được bằng terminal thường và bằng công cụ serial_read của
 * agent; tổng kiểm bắt lỗi do Bluetooth gây ra. Danh sách câu và lệnh:
 * docs/TELEMETRY_PROTOCOL.md. */
#ifndef LENH_CHU_H
#define LENH_CHU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LENH_CHU_DONG_TOI_DA        72U     /* thân lệnh dài nhất, không tính '$' và xuống dòng */
#define LENH_CHU_SO_THAM_SO_TOI_DA        6U
#define LENH_CHU_DONG_HET_GIO_MS 1000U   /* dòng '$' chưa xong sẽ bị bỏ sau khoảng này */

typedef struct {
    uint8_t so_tham_so;                    /* 0: dòng sai dạng hoặc quá dài */
    char   *ds_tham_so[LENH_CHU_SO_THAM_SO_TOI_DA];     /* ds_tham_so[0] là tên lệnh, đã đổi sang chữ hoa */
    bool    co_tong_kiem;
    bool    dung_tong_kiem;
} lenh_chu_t;

typedef enum {
    LENH_CHU_CHUYEN_TIEP = 0,                /* không phải của ta: lệnh một byte */
    LENH_CHU_DANG_NHAN,                    /* đã nhận, dòng chưa đủ */
    LENH_CHU_DU_DONG,                    /* *lenh đang chứa một dòng hoàn chỉnh */
} lenh_chu_nhan_t;

/* Xoá bộ đệm dòng lệnh chữ đang nhận dở. */
void      lenh_chu_dat_lai(void);
/* Nạp một byte vừa nhận. Các chuỗi trong lenh trỏ vào bộ đệm dòng của phần lệnh chữ và
 * còn dùng được tới lần gọi sau. */
/* Ghép từng byte nhận được thành dòng lệnh $LỆNH,...*CS; đủ dòng thì phân tích. */
lenh_chu_nhan_t lenh_chu_nhan_byte(uint8_t c, uint32_t bay_gio_ms, lenh_chu_t *lenh);

/* Gửi "$<nội dung>*CS\n"; nội dung định dạng bằng in_chuoi (không có '$' ở đầu). */
/* Gửi một dòng $... kèm mã kiểm tra. */
void lenh_chu_gui(const char *dinh_dang, ...) __attribute__((format(printf, 1, 2)));

/* Tính mã kiểm tra XOR cho dòng lệnh chữ. */
uint8_t lenh_chu_tong_kiem(const char *s, size_t do_dai);
/* So sánh 2 chuỗi không phân biệt hoa thường. */
bool    lenh_chu_so_chuoi(const char *a, const char *b);            /* không phân biệt hoa thường */
/* Số thập phân không có số mũ ("-0.045", "28", "+1.5"); không dùng strtof vì nó kéo
 * theo strtod dùng heap của newlib. */
/* Đọc số thực từ chuỗi. */
bool    lenh_chu_doc_so_thuc(const char *s, float *ra);
/* Đọc số nguyên dương từ chuỗi. */
bool    lenh_chu_doc_so_nguyen(const char *s, uint32_t *ra);
/* Cố định 5 chữ số thập phân ("0.04500"), đủ cho mọi tham số chỉnh được. */
int     lenh_chu_in_so_thuc(char *bo_dem, size_t kich_thuoc, float v);

#endif

/* ===================================================================== */
/* GIAO THỨC NHỊ PHÂN VỚI DESKTOP HUB  (file gốc: app/binlink.h) */
/* ===================================================================== */

/* Giao thức đóng khung nhị phân qua module BLE ở J10 (USART1, 9600 8N1). Chiều xuống 8
 * byte, tối đa 30 Hz: [AA 55 | CMD SL SR FLAGS SEQ | CRC8]. CRC8 đa thức 0x07 tính
 * trên 5 byte CMD..SEQ. SL/SR là phần trăm kiểu int8 (-100..100). FLAGS: bit0 tăng
 * tốc, bit1 tự động, bit2 lùi. CMD 0x01 LÁI, 0x02 PHANH, 0x03 ĐẶT_TỐC_ĐỘ (SL = % giới
 * hạn từ xa), 0x04 HIỆU_CHUẨN_IMU, 0x05 ĐẶT_PID (SL/SR/FLAGS = kp/ki/kd thô đã lượng
 * tử), 0x06 MODE (SL = HUB_CHE_DO_*, SR = mã lệnh 1..127, FLAGS = tham số). SEQ đếm
 * mọi khung Hub gửi; bị hụt là mất một khung chiều xuống. MODE là kênh tin cậy cho
 * RUN/ARM/MANUAL/RESUME: Hub gửi lặp cùng mã lệnh tới khi ACK chiều lên báo lại đúng
 * mã đó. Mã lệnh lặp không bao giờ chạy hai lần, nên gửi lại không thể khởi động lượt
 * chạy thứ hai. Chiều lên 20 byte, 10 Hz: [55 AA | PH PH RL RL EL ER T0 T1 T2 T3 VB ST
 * YW YW TS AK LO | CRC8]. CRC8 tính trên 17 byte dữ liệu. Góc chúc/lắc/quay kiểu int16
 * theo 0,1 độ (góc quay quy về +-180, 0 = hướng xuất phát), encoder int8 theo
 * HUB_TI_LE_ENCODER xung mỗi 100 ms, ToF uint8 cm cho cả bốn cảm biến (0xFF = không
 * thấy vật), VBAT uint8 theo 0,1 V. STATUS: bit0 mất sóng, bit1 có kết nối, bit2 tự
 * động, bit3 pin yếu, bit4..6 trạng thái máy, bit7 đang giữ SW3. TS = bộ đếm khung
 * chiều lên (bị hụt là mất khung chiều lên), AK = mã MODE xử lý gần nhất (bit7 bật: bị
 * từ chối), LO = số khung chiều xuống đã mất (quay vòng). 20 byte = một lần thông báo
 * của HM-10. Mất sóng: HUB_MAT_SONG_MS không có khung hợp lệ -> gọi mat_ket_noi() một
 * lần và bit mất sóng giữ nguyên tới khung hợp lệ kế tiếp. Giao thức chữ '$' vẫn chạy:
 * mỗi byte được đưa vào đây trước và chỉ chuyển sang bộ đọc lệnh chữ khi không có
 * phiên nhị phân nào, nên hai kiểu đóng khung không bao giờ giành byte của nhau. */
#ifndef LENH_HUB_H
#define LENH_HUB_H

#include <stdbool.h>
#include <stdint.h>

#define HUB_DO_DAI_KHUNG       8U
#define HUB_DO_DAI_TELEMETRY         20U
#define HUB_DONG_BO0           0xAAU
#define HUB_DONG_BO1           0x55U
#define HUB_TI_LE_ENCODER       4     /* số xung mỗi đơn vị EL/ER: +-127 tương ứng 60 cm/s, framing.py dùng cùng số này */

#define HUB_LENH_LAI       0x01U
#define HUB_LENH_PHANH       0x02U
#define HUB_LENH_DAT_TOC_DO   0x03U
#define HUB_LENH_HIEU_CHUAN_IMU   0x04U
#define HUB_LENH_DAT_PID     0x05U
#define HUB_LENH_CHE_DO        0x06U

/* Yêu cầu MODE (byte SL của khung MODE). */
#define HUB_CHE_DO_CHAY        1U    /* SẴN SÀNG -> chạy tự động */
#define HUB_CHE_DO_SAN_SANG        2U    /* về SẴN SÀNG (không áp dụng khi đang chạy) */
#define HUB_CHE_DO_LAI_TAY     3U    /* SẴN SÀNG -> LÁI TAY */
#define HUB_CHE_DO_CHAY_TIEP     4U    /* PHỤC HỒI -> chạy tiếp, FLAGS = vạch chia phần (0xFF = giữ nguyên) */
#define HUB_CHE_DO_HIEU_CHUAN_GYRO   5U    /* SẴN SÀNG: học lại độ lệch gyro, đặt góc quay về 0 */
#define HUB_ACK_TU_CHOI     0x80U /* bit trong AK chiều lên: yêu cầu bị từ chối */
#define HUB_GIU_DUNG_KHAN_MS   300U  /* có khung PHANH gần như vậy = E-STOP của Hub đang giữ */

#define HUB_CO_TANG_TOC      0x01U
#define HUB_CO_TU_DONG       0x02U
#define HUB_CO_LUI        0x04U

#define HUB_TT_MAT_SONG     0x01U
#define HUB_TT_CO_KET_NOI         0x02U
#define HUB_TT_TU_DONG         0x04U
#define HUB_TT_PIN_YEU     0x08U
#define HUB_TT_NUT_SW3      0x80U

/* Lượng tử hoá ĐẶT_PID, desktop_hub/core/framing.py dùng cùng số này. */
#define HUB_TI_LE_PID_KP    0.005f
#define HUB_TI_LE_PID_KI    0.05f
#define HUB_TI_LE_PID_KD    0.005f

typedef struct {
    void (*lai)(int8_t sl, int8_t sr, uint8_t co);   /* phần trăm, kiểu lái xe tăng */
    void (*phanh)(void);                                  /* Dừng khẩn / mất sóng */
    void (*dat_toc_do)(uint8_t phan_tram_dat);                   /* giới hạn tốc độ từ xa */
    void (*hieu_chuan)(void);                                  /* hiệu chuẩn IMU */
    void (*dat_pid)(uint8_t kp_tho, uint8_t ki_tho, uint8_t kd_tho);
    bool (*che_do)(uint8_t yeu_cau, uint8_t tham_so);               /* yêu cầu MODE: true = chấp nhận */
    void (*mat_ket_noi)(void);                              /* mất sóng: Hub im lặng */
} hub_ham_xu_ly_t;

/* Khởi tạo giao thức nhị phân với Desktop Hub. */
void hub_khoi_dong(void);
/* Xoá trạng thái nhận khung đang dở. */
void hub_dat_lai(void);
/* Đăng ký các hàm xử lý lệnh lái, phanh, đổi chế độ từ Hub. */
void hub_dat_ham_xu_ly(const hub_ham_xu_ly_t *ham_xu_ly);

/* Nạp một byte vừa nhận. true: giao thức nhị phân đã nhận byte này (đang trong khung,
 * là byte đồng bộ, hoặc là byte chữ bị cấm khi có phiên). */
bool hub_nhan_byte(uint8_t c, uint32_t bay_gio_ms);

/* Vòng lặp chính: chạy cơ chế mất sóng 500 ms và telemetry 10 Hz. */
/* Gọi ở vòng lặp chính: kiểm tra mất sóng, gửi telemetry 10 lần/giây. */
void hub_phuc_vu(uint32_t bay_gio_ms, uint8_t trang_thai_may);

/* Hub có đang gửi lệnh đều không. */
bool hub_dang_noi(uint32_t bay_gio_ms);   /* có khung hợp lệ trong giây vừa qua */
/* Đã từng nhận được khung nào từ Hub chưa. */
bool hub_da_thay(void);                /* đã từng có khung hợp lệ kể từ lúc bật */
/* Có đang ở trạng thái mất sóng (tự phanh) không. */
bool hub_mat_song(void);
/* Hub có đang giữ nút dừng khẩn E-STOP không. */
bool hub_dang_dung_khan(uint32_t bay_gio_ms);   /* Hub đang gửi PHANH liên tục (E-STOP đang chốt) */
/* Số khung lệnh bị mất (theo số thứ tự). */
uint8_t hub_so_khung_mat(void);                /* số khung chiều xuống bị mất (quay vòng) */

/* CRC-8 đa thức 0x07 (dùng chung với bộ thử không có ASCII). */
uint8_t hub_crc8(const uint8_t *du_lieu, uint32_t do_dai);

#endif

/* ===================================================================== */
/* THAM SỐ CHỈNH ĐƯỢC QUA BLUETOOTH  (file gốc: control/params.h) */
/* ===================================================================== */

/* Các tham số chỉnh được lúc chạy. Giá trị mặc định lấy từ cau_hinh.h; Hub đổi chúng
 * qua Bluetooth ($SET) không cần nạp lại, và $SAVE giữ chúng qua lúc mất điện. Bên
 * ghi: vòng lặp chính, qua tham_so_dat(). Bên đọc: mọi ngữ cảnh, kể cả ngắt 1 kHz. Mỗi
 * trường là một số float 32 bit căn lề, nên mỗi lần đọc và ghi là một truy cập nguyên
 * tử trên Cortex-M4. */
#ifndef THAM_SO_H
#define THAM_SO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pid_kv, pid_ks, pid_kp, pid_ki, pid_kd;   /* vòng tốc độ bánh */
    float doi_dan_xung;                        /* độ rộng xung đổi tối đa mỗi bước vòng tốc độ */
    float toc_do_chay_cms, gia_toc_tang_cms2, gia_toc_giam_cms2;
    float nhin_truoc_min_cm, nhin_truoc_max_cm, nhin_truoc_kv_s;    /* tầm nhìn trước tự co giãn của Pure Pursuit */
    float omega_toi_da_rads;
    float gia_toc_ngang_cms2;                       /* giới hạn gia tốc ngang: v_cua = sqrt(a_lat * R) */
    float lech_ngang_k;                            /* hệ số kéo về đường theo lệch ngang, 0 = Pure Pursuit thuần */
    float lai_tay_toc_do_cms, lai_tay_quay_rads;
    float ghi_toc_do_max_cms, hanh_lang_cm, cheo_dung_mm;   /* chạy theo đường lái mẫu, xem cau_hinh.h */
    float hang_rao_cm, hang_rao_chay_cm;
    float ne_sang_ben_cm, ne_toi_da, som_toi_thieu_mm, som_toi_da_mm;
    float he_so_sua, sua_toi_da_cm;
    float gyro_he_so;                       /* hệ số nhân tốc độ quay, đo bằng cách quay tay */
    float tof_bu0, tof_bu1, tof_bu2, tof_bu3;   /* 28/11: sai số cộng vào số đo từng ToF (mm), $CAL,TOF */
    float odo_k;                            /* 28/11: hệ số nhân quãng đường bánh xe, $CAL,ODO */
} tham_so_t;

/* Con trỏ tới bộ tham số đang dùng. */
const tham_so_t *tham_so_xe(void);
/* Chép nguyên bộ tham số (đọc an toàn từ trong ngắt). */
void tham_so_chup(tham_so_t *ra);   /* bản sao nhất quán, gọi an toàn từ ngắt */
/* Đưa mọi tham số về giá trị mặc định. */
void tham_so_mac_dinh(void);                            /* trả về giá trị trong cau_hinh.h */
/* Đổi một tham số theo tên (lệnh $SET); kiểm tra nằm trong khoảng cho phép. */
bool tham_so_dat(const char *ten, float gia_tri);     /* false: tên lạ hoặc ngoài khoảng */
/* Đọc giá trị một tham số theo tên. */
bool tham_so_doc(const char *ten, float *gia_tri);    /* false: tên lạ */
/* Khoảng cho phép của tham số thứ i. */
bool tham_so_khoang(const char *ten, float *lo, float *hi);

/* Số lượng tham số chỉnh được (29). */
uint8_t     tham_so_so_luong(void);
/* Tên của tham số thứ i. */
const char *tham_so_ten(uint8_t chi_so);
/* Giá trị của tham số thứ i. */
float       tham_so_gia_tri(uint8_t chi_so);

/* Số lượng tham số chỉnh được (29). */
/* Ảnh lưu flash: tham_so_so_luong() số float theo thứ tự bảng. */
void     tham_so_xuat(float *ra);
/* Nạp bộ tham số đọc từ flash. */
bool     tham_so_nhap(const float *in, uint32_t dem, uint32_t crc);   /* false: giữ giá trị mặc định */
/* Mã kiểm tra của bộ tham số (phát hiện dữ liệu flash hỏng). */
uint32_t tham_so_crc(const float *in, uint32_t dem);

#endif

/* ===================================================================== */
/* VỊ TRÍ XE (ODOMETRY)  (file gốc: control/odometry.h) */
/* ===================================================================== */

/* Định vị suy đoán: quãng đường lấy từ encoder bánh, hướng lấy từ gyro (mất IMU thì
 * dùng hướng theo encoder). Hệ toạ độ: cm, hướng ngược kim đồng hồ tính từ +X. Gốc là
 * chỗ odo_dat_lai() đặt - với một lượt chạy thì đó là vị trí của chính chiếc xe lúc
 * xuất phát. */
#ifndef ODOMETRY_H
#define ODOMETRY_H

#include <stdbool.h>

typedef struct {
    float x, y, th;
} vi_tri_t;

/* Đặt lại vị trí xe (x, y, góc) - gọi lúc bắt đầu chạy. */
void odo_dat_lai(const vi_tri_t *vi_tri);
/* Bật/tắt dùng gyro cho góc (tắt khi IMU hỏng). */
void odo_dung_gyro(bool on);
/* Cập nhật vị trí xe từ quãng đường 2 bánh trong 1 ms (trộn với gyro). */
void odo_cap_nhat_banh(float d_trai_cm, float d_phai_cm);   /* ngắt 1 kHz */
/* Cộng thêm một góc quay đo bằng gyro. */
void odo_cong_gyro(float d_goc_rad);                        /* vòng lặp chính */
/* Đưa tốc độ quay mới nhất từ gyro vào odometry. */
void odo_dat_toc_do_gyro(float gyro_z_rads);                   /* nạp tốc độ quay mới nhất để kiểm tra trượt */
/* Đọc vị trí hiện tại của xe (x, y, góc) an toàn khi đang có ngắt. */
void odo_lay(vi_tri_t *ra);
/* Dời vị trí xe sang ngang (sửa lệch bằng ToF). */
void odo_dich_ngang(float d_ngang_cm);   /* định vị lại bằng tường: đẩy nhẹ theo trục ngang của xe */
/* Dời vị trí xe theo chiều dọc (sửa lệch bằng ToF trước). */
void odo_dich_doc(float d_doc_cm);
void odo_xoay(float d_goc_rad);       /* 29/11: sửa góc bằng ToF chạm khối cố định (+ = trái) */   /* định vị lại bằng ToF phía trước: đẩy nhẹ theo hướng mũi xe */

/* Đưa góc về khoảng -π..+π. */
float quy_ve_pi(float a);

#endif

/* ===================================================================== */
/* BỘ PI TỐC ĐỘ BÁNH  (file gốc: control/motor_pid.h) */
/* ===================================================================== */

/* Hai vòng tốc độ bánh độc lập: bù thuận chiều + PID, đầu ra là độ rộng xung PWM. */
#ifndef PID_BANH_H
#define PID_BANH_H

typedef struct {
    float integral;       /* vôn */
    float do_rong_xung_cuoi;      /* để giới hạn tốc độ đổi xung (chống xung áp) */
    float muc_tieu_cuoi;    /* dấu của mục tiêu khác 0 gần nhất: để phát hiện đổi chiều */
    float do_duoc_cuoi;  /* tốc độ bánh lần trước: khâu D tính theo giá trị đo */
} pid_banh_t;

/* Xoá trạng thái bộ PI của 1 bánh. */
void  pid_banh_dat_lai(pid_banh_t *pid);
/* muc_tieu/do_duoc theo cm/s; trả về độ rộng xung -1..+1 cho điện áp pin đã cho. */
/* Bộ PI 1 bánh: từ tốc độ đặt và tốc độ đo ra duty PWM (có bù pin, chống bão hoà). */
float pid_banh_buoc(pid_banh_t *pid, float muc_tieu, float do_duoc, float dien_ap_pin, float dt);

#endif

/* ===================================================================== */
/* NHỊP ĐIỀU KHIỂN 1 kHz  (file gốc: app/control_task.h) */
/* ===================================================================== */

/* Tác vụ thời gian thực 1 kHz: encoder, odometry, bộ an toàn, vòng tốc độ bánh. */
#ifndef DIEU_KHIEN_H
#define DIEU_KHIEN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DK_THA_TROI = 0,     /* tắt ngõ ra, xe lăn tự do */
    DK_PHANH,         /* đoản mạch cuộn dây */
    DK_VAN_TOC,      /* vòng kín tốc độ bánh, bộ an toàn được quyền đè */
} che_do_dk_t;

/* Thời gian chạy của nhịp 1 kHz, đo bằng bộ đếm chu kỳ DWT. */
typedef struct {
    uint32_t us_cuoi;
    uint32_t max_us;       /* nhịp chậm nhất trong cửa sổ hiện tại */
    uint32_t trung_binh_us;       /* nhịp trung bình trong cửa sổ hiện tại */
    uint32_t qua_ngan_sach;  /* số nhịp dài hơn VONG_LAP_NGAN_SACH_US, kể từ lúc bật */
    uint32_t so_lan_qua_gio;     /* số nhịp vẫn chạy khi nhịp sau đã tới hạn, kể từ lúc bật */
    uint32_t so_nhip;
} thong_ke_dk_t;

/* Khởi tạo nhịp điều khiển 1 kHz (encoder, odometry, PI, an toàn) và bật ngắt. */
void dk_khoi_dong(void);
/* Chọn chế độ bánh: chạy theo tốc độ / phanh / thả trôi. */
void dk_dat_che_do(che_do_dk_t che_do);
/* Đặt lệnh chuyển động: tốc độ tiến v (cm/s) và tốc độ quay w (rad/s). */
void dk_dat_van_toc(float v_cms, float omega_rads);
/* Cập nhật điện áp pin cho bộ PI bù sụt áp. */
void dk_dat_dien_ap_pin(float von);
/* Chạy thử 1 động cơ ở duty cố định trong 1,5 s (lệnh $TEST,MOTOR). */
void dk_thu_dong_co(float do_rong_xung_trai, float do_rong_xung_phai);   /* bàn thử: PWM thô vòng hở */
/* Đọc tốc độ đo được của 2 bánh (cm/s). */
void dk_lay_toc_do_banh(float *trai_cms, float *phai_cms);   /* đo được */
/* Đọc tốc độ đặt của 2 bánh. */
void dk_lay_muc_tieu(float *trai_cms, float *phai_cms);        /* ra lệnh */
/* Tổng số xung encoder 2 bánh từ lúc bật. */
void dk_lay_tong_encoder(int32_t *trai, int32_t *phai);         /* số xung kể từ lúc bật */
/* Thống kê thời gian chạy của ngắt 1 kHz (để kiểm tra ngân sách 350 µs). */
void dk_thong_ke(thong_ke_dk_t *ra, bool dat_lai_cua_so);

#endif

/* ===================================================================== */
/* ĐƯỜNG ĐI (kiểu dữ liệu + tra cứu)  (file gốc: navigation/golden_path.h) */
/* ===================================================================== */

/* Quỹ đạo Lượt 2 đi qua 17 khối cố định đã công bố. Bảng nằm trong du_lieu_duong_di.c,
 * do firmware/tools/gen_golden_path.py sinh sẵn bằng bộ tìm đường của trình mô phỏng.
 * Các điểm cách đều nhau, nên quãng đường = chỉ số * bước. Hệ toạ độ: hệ XUẤT PHÁT.
 * (0, 0) là tâm trục bánh lúc bắt đầu chạy, +Y là hướng mũi xe, +X sang phải - tức
 * trục của sân dịch đi g_goc_duong_tren_san, không có phép xoay. */
#ifndef DUONG_CHINH_H
#define DUONG_CHINH_H

#include <stdint.h>

typedef struct {
    int16_t x_mm, y_mm;
} diem_duong_t;

typedef struct {
    const diem_duong_t *diem;
    const uint8_t   *toc_do_max_cms;       /* giới hạn tốc độ theo độ cong tại mỗi điểm */
    const uint16_t  *moc_s_mm;      /* quãng đường của từng mốc chạy tiếp */
    uint16_t n;
    uint16_t buoc_mm;
} duong_t;

extern duong_t          g_duong_chinh;
/* 01/12 thi: true: đường chính dùng bảng tốc độ Lượt 1 (nhanh), false: bảng Lượt 2. */
void duong_chon_bang_luot1(bool luot1);
/* 01/12 thi: > 0: duong_toc_do_max_tai giới hạn thêm để bánh ngoài ở khúc cua không quá chừng này (cm/s); 0: tắt. */
void duong_dat_v_banh_toi_da(float v_cms);
extern const diem_duong_t g_goc_duong_tren_san;     /* vị trí (0, 0) trên sân: đặt xe ở đây */
extern const diem_duong_t g_khoi_co_dinh[];        /* tâm các khối, hệ xuất phát */
extern const uint8_t   g_so_khoi_co_dinh;
/* Các vị trí bốc thăm của Lượt 2 (hệ xuất phát) và mỗi vị trí một đường vòng tính sẵn:
 * cả một đường từ xuất phát tới đích, né luôn khối được bốc vào vị trí đó. Khi một tia
 * ToF phía trước không giải thích được khớp vị trí, bộ bám đường được chuyển sang
 * g_duong_vong[k] trong lúc xe vẫn chạy. */
extern const uint8_t   g_so_duong_vong;
extern const diem_duong_t g_vi_tri_boc_tham[];
extern const duong_t    g_duong_vong[];
/* Mốc 0 là xuất phát; mốc k là vị trí ngay sau khi cả xe đã qua vạch chia phần k - chỗ
 * luật cho đặt xe lại sau một lần "chỉnh xe". */
extern const uint8_t   g_so_moc_duong;

/* Chiều dài một đường đi (cm). */
float duong_chieu_dai_cm(const duong_t *duong);
/* Toạ độ điểm trên đường ở quãng đường s. */
void  duong_diem_tai(const duong_t *duong, float s_cm, float *x_cm, float *y_cm);
/* Hướng của đường ở quãng đường s. */
float duong_huong_tai(const duong_t *duong, float s_cm);

/* Độ cong rời rạc có dấu tại điểm i (1/cm, + = trái): đường tròn qua pts[i-1..i+1].
 * Bằng 0 ở chỗ bảng thẳng hoặc suy biến. */
float duong_do_cong_tai(const duong_t *duong, uint16_t i);

/* Tốc độ tối đa tại quãng đường s: giới hạn trong bảng và, khi gia_toc_ngang_cms2 > 0,
 * thêm giới hạn ngang sqrt(a_lat / |độ cong|) theo hình học tại chỗ. */
/* Tốc độ tối đa tại quãng đường s theo độ cong. */
float duong_toc_do_max_tai(const duong_t *duong, float s_cm, float gia_toc_ngang_cms2);

/* Hướng đi dọc chữ U tại một điểm trên sân (cm, rad): luật 5 đặt xe chạy lại với mũi
 * hướng theo làn, không theo đường. */
float duong_huong_lan(float x_cm, float y_cm);

/* Quãng đường của điểm trên đường gần (x, y) nhất, tìm trong khoảng s_tu tới s_den.
 * kc_cm (tuỳ chọn) nhận khoảng cách tới điểm đó. */
float duong_chieu_xe(const duong_t *duong, float x_cm, float y_cm, float s_tu, float s_den, float *kc_cm);

#endif

/* ===================================================================== */
/* BÁM ĐƯỜNG PURE PURSUIT  (file gốc: control/pure_pursuit.h) */
/* ===================================================================== */

/* Bộ bám đường Pure Pursuit. */
#ifndef BAM_DUONG_H
#define BAM_DUONG_H

#include <stdbool.h>
typedef struct {
    const duong_t *duong;
    float s;              /* quãng đường của hình chiếu xe lên đường, cm */
} bam_duong_t;

typedef struct {
    float do_cong;      /* 1/cm, dương = rẽ trái */
    float sai_huong;    /* góc tới điểm nhìn trước trong hệ toạ độ xe, rad */
    float lech_ngang;    /* khoảng cách tới đường, cm (>= 0) */
    float lech_ngang_co_dau;     /* lệch ngang có dấu, cm: + = xe nằm bên trái đường */
    float s;
    float quang_con_lai;      /* số cm còn lại tới cuối đường */
    bool  xong;
} bam_duong_ra_t;

/* v_cms là tốc độ đang ra lệnh: độ cong ra lệnh được kẹp sao cho v^2 * độ cong không
 * bao giờ vượt giới hạn gia tốc ngang. */
/* THUẬT TOÁN CHÍNH: tìm điểm nhắm phía trước trên đường, tính độ cong cần quẹo. */
void bam_duong_cap_nhat(bam_duong_t *pp, const vi_tri_t *vi_tri, float nhin_truoc_cm,
                         float v_cms, bam_duong_ra_t *ra);

#endif

/* ===================================================================== */
/* HỒ SƠ TỐC ĐỘ  (file gốc: control/vel_profile.h) */
/* ===================================================================== */

/* Hồ sơ tốc độ hình thang dọc theo một đường đã lưu. */
#ifndef HO_SO_TOC_DO_H
#define HO_SO_TOC_DO_H
/* Tốc độ cao nhất cho phép tại quãng đường s sao cho mọi giới hạn độ cong phía trước
 * (toc_do_max trong bảng và giới hạn ngang gia_toc_ngang_cms2), cùng việc dừng ở cuối
 * đường, vẫn đạt được với mức giảm tốc `decel`. gia_toc_ngang_cms2 <= 0 thì tắt số
 * hạng ngang. */
/* Tốc độ tối đa cho phép ở vị trí này (chậm lại trước khúc cua và cuối đường). */
float ho_so_toc_do_gioi_han(const duong_t *duong, float s_cm, float v_chay, float giam_toc,
                        float gia_toc_ngang_cms2);

/* Đưa v_hien_thoi dần về v_muc_tieu mà không vượt mức tăng/giảm tốc. */
/* Tăng / giảm tốc độ từ từ theo gia tốc cho phép. */
float ho_so_toc_do_tang_dan(float v_hien_thoi, float v_muc_tieu, float gia_toc, float giam_toc, float dt);

#endif

/* ===================================================================== */
/* LÀM MƯỢT ĐƯỜNG  (file gốc: navigation/path_smooth.h) */
/* ===================================================================== */

/* Bộ dựng cung chuyển tiếp mượt: đổi đường gấp khúc qua các điểm đến thành bảng điểm
 * cách đều, mỗi góc là một cung tròn bo (liên tục bậc G1, độ cong không đổi trong mỗi
 * góc - cung độ cong đều giữ gia tốc ngang đúng bằng v^2/R, đường Bezier bậc hai thì
 * không). Chỉ dùng bộ đệm tĩnh, không cấp phát động. Góc 90 độ bán kính R có độ dài
 * tiếp tuyến t = R; góc 45 độ thì t = R * tan(22,5 độ) = 0,41 R. Chỗ hai cạnh kề quá
 * ngắn thì bán kính co lại (t bị giới hạn bởi phần trống của mỗi cạnh) để cung không
 * bao giờ lấn sang góc bên cạnh. R = 8,0 cm cần cạnh >= 16 cm cho góc 90 độ: góc bo
 * nằm gọn trong ô lưới 16,8 cm. */
#ifndef LAM_MUOT_H
#define LAM_MUOT_H

#include <stdbool.h>
#include <stdint.h>
#define LAM_MUOT_SO_DIEM_DEN_TOI_DA   128U  /* các điểm đến đưa vào */
#define LAM_MUOT_SO_DIEM_TOI_DA  512U  /* các điểm lấy mẫu đưa ra */
#define LAM_MUOT_SO_MOC_TOI_DA 32U

typedef struct {
    diem_duong_t diem[LAM_MUOT_SO_DIEM_TOI_DA];
    uint8_t   toc_do_max_cms[LAM_MUOT_SO_DIEM_TOI_DA];
    uint16_t  moc_s_mm[LAM_MUOT_SO_MOC_TOI_DA];
    duong_t    duong;              /* khung nhìn trên các bộ đệm ở trên */
    uint8_t   so_moc;
} lam_muot_t;

/* Dựng đường đã lấy mẫu. wp là đường gấp khúc theo mm (giống du_lieu_duong_di.c),
 * chi_so_moc liệt kê chỉ số các điểm đến (tăng dần) sẽ thành mốc chạy tiếp; mốc ở góc
 * thì nằm giữa cung. Các mẫu trên cung được ghi sẵn toc_do_max = sqrt(A_LAT_MAX *
 * R_eff); giới hạn ALAT lúc chạy trong duong_toc_do_max_tai() áp thêm lên trên. false:
 * tham số sai, đường suy biến, hoặc tràn bộ đệm. */
/* Biến danh sách góc thành đường cong mượt (bo góc, chia điểm đều). */
bool lam_muot_dung(lam_muot_t *ra, const diem_duong_t *wp, uint16_t so_diem_den,
                       uint16_t buoc_mm, float ban_kinh_vong_cm,
                       const uint8_t *chi_so_moc, uint8_t so_moc);

#endif /* LAM_MUOT_H */

/* ===================================================================== */
/* HÌNH HỌC TIA ToF  (file gốc: navigation/tof_ray.h) */
/* ===================================================================== */

/* Hình học của một mẫu ToF: tia của cảm biến kết thúc ở đâu. */
#ifndef TIA_TOF_H
#define TIA_TOF_H

#include <stdbool.h>
#include <stdint.h>
/* Hai cảm biến chéo: chỉ tia của chúng cắt tường hai bên khi xe chạy thẳng (hai cái
 * trước +-10 độ nhìn dọc theo tường). */
#define TOF_CHEO_TRAI  0U    /* XSHUT_1, gắn +45 độ */
#define TOF_CHEO_PHAI 3U    /* XSHUT_4, gắn -45 độ */

/* Đầu vào của một bước định vị lại bằng tường. */
typedef struct {
    uint16_t d_trai_mm;      /* tia chéo trái, bằng TOF_NGOAI_TAM khi trống */
    uint16_t d_phai_mm;     /* tia chéo phải */
    float omega_rads;        /* tốc độ quay hiện tại của xe */
} tia_tof_t;

/* Đúng khi một trong các khối cố định của bản đồ giải thích được tia chạm này. */
/* Điểm chạm đó có trùng một trong 17 khối đã biết không. */
bool tia_tof_cham_khoi_co_dinh(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm);

/* Vị trí (cm, cùng hệ toạ độ với vị trí xe) của bề mặt mà một mẫu ToF chạm vào - dùng để vẽ bản đồ ở Lượt 1. */
void tia_tof_cham(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float *x_cm, float *y_cm);
/* Số đo ToF dự kiến (cm, gần nhất trong cả nón) tới 17 khối cố định từ tư thế vi_tri; > tam_cm: không thấy. */
float tof_du_kien_cm(const vi_tri_t *vi_tri, uint8_t cam_bien, float tam_cm);
/* Tự chỉnh vị trí theo khối cố định: từ một số đo ToF chạm khối đã biết, tính lượng dời (cm) theo
 * ngang (+ = trái xe) và dọc (+ = trước) để số đo dự kiến khớp số đo thật. false: không dùng được. */
/* lech_toi_da_cm: số đo lệch dự kiến quá chừng này là vật khác; buoc_toi_da_cm: mỗi số đo sửa tối đa chừng này
 * (thường SK_LECH_TOI_DA_CM / SK_BUOC_TOI_DA_CM; đoạn đầu đường chính rộng hơn, xem SK_DAU_CM). */
bool tof_sua_theo_khoi(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float lech_toi_da_cm,
                       float buoc_toi_da_cm, float *d_ngang_cm, float *d_doc_cm, float *d_goc_rad);
/* d_goc_rad (29/11): khác NULL thì sửa cả góc xe (rad, + = trái), chia phần sai lệch theo độ nhạy của số đo với
 * ngang / dọc / góc; NULL: chỉ sửa vị trí như trước. */

/* Khối ngẫu nhiên (luật: một khối 10 cm trong cột phải), ước lượng từ số đo ToF bằng mô hình:
 * thử VN_UV_N x VN_UV_N vị trí tâm quanh lần thấy đầu, mỗi số đo của cả 4 ToF (kể cả "không
 * thấy gì") cộng sai số giữa số đo thật và số đo dự kiến (nón ToF, cả 17 khối cố định) vào từng
 * vị trí; chọn vị trí sai số nhỏ nhất. */
typedef struct {
    bool  co;                 /* đã chốt */
    bool  dang_gom;           /* đã thấy, đang gom số đo */
    float x, y;               /* tâm khối đã chốt (lúc tìm đường), hệ xuất phát (cm) */
    float x0, y0;             /* tâm lưới vị trí thử */
    float loi[VN_UV_N * VN_UV_N];
    uint16_t n, n_cham;       /* số đo đã gom / số đo chạm vật lạ */
    int16_t k_chot;           /* ô thử đang dùng để tìm đường */
    uint8_t so_doi_khung;     /* số lần đã dời khung thử (tối đa 2: không dời mãi khi mô hình lệch) */
    /* 30/11: khối lạ đã chốt trước đó (chốt lại ở vật đang chặn không xoá chúng; xe thật 30/11 chốt lại
     * khối ngẫu nhiên sang khối cố định đặt lệch rồi quên khối thật, đổi đường 4 lần). A* chặn cả chúng. */
    float cu_x[VN_CU_TOI_DA], cu_y[VN_CU_TOI_DA];
    uint8_t so_cu;
    float som_x, som_y;       /* 30/11: vật lạ thấy sớm trên đường vòng đang chờ xác nhận ... */
    uint8_t som_dem;          /* ... và số mẫu liên tiếp đã thấy nó */
    uint8_t luat_mask;        /* 01/12 08:45 (LUAT_4_O): bit o-1 = đã biết ô luật o có khối (nhớ suốt lượt) */
    int8_t o4;                /* 03/12 (LUOT2_NHANH): ô 4 0 chưa biết, 1 có khối, -1 trống (luat_o4_nap) */
    uint8_t o4_co, o4_trong;  /* ... số lần thấy có / thấy trống */
} vat_ngau_t;
void vn_dat_lai(vat_ngau_t *vn);
/* 03/12: dò riêng ô 4 bằng một số đo ToF (toạ độ đường + gốc ox, oy trên sân). Trả true lúc vừa biết ô 4 có khối (đã chốt
 * khối ở tâm ô 4 nếu chưa chốt khối nào, đã đánh dấu ô): bên gọi tìm đường lại. */
bool luat_o4_nap(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float ox, float oy);
/* 30/11 (xe thật, sân trường): đang đi đường vòng A* (khối ngẫu nhiên đã chốt) mà ToF thấy vật lạ cách
 * VN_SOM_MIN_MM..VN_SOM_MAX_MM, nằm sát đường phía trước, không phải khối cố định của map, không phải khối đã
 * chốt hay vật đã tránh, trong sân: sau VN_SOM_XAC_NHAN mẫu liên tiếp cùng chỗ thì thêm tâm vật vào cu_x/cu_y
 * và trả true để tìm đường lại ngay khi đang chạy (trước: chạy tới khi bị chặn ở 11 cm rồi lùi). goc_y_cm: y
 * của gốc hệ xuất phát trên sân (bỏ vật ngoài vạch xuất phát / đích). */
bool vn_som_vat_tren_duong(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm,
                           const duong_t *duong, float s_xe, float goc_y_cm, float *x_cm, float *y_cm);
/* 30/11: điểm ToF chạm nằm ngoài vạch xuất phát / đích (y sân < 0): ngoài sân, không phải vật lạ cần tránh. */
bool tia_tof_ngoai_vach(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float goc_y_cm);

/* Mẫu ToF Lượt 1 (29/11, ý của nhóm Tuấn): số đo NHỎ NHẤT của từng ToF trên mỗi đoạn MTL_O_CM của
 * đường chính, ghi ở lượt chạy sạch đầu tiên (chưa có khối ngẫu nhiên). Lượt sau so với mẫu này thay vì
 * so với map, nên khối trên sân lệch vài cm hay mô hình nón sai đều không thành vật lạ. */
#define MTL_O_CM     3.0f
#define MTL_SO_O     96                     /* 288 cm, đường chính 270 cm */
typedef struct {
    uint16_t mm[MTL_SO_O][SO_TOF];          /* 0 = chưa ghi; 0xFFFF = không thấy gì */
    bool co;                                /* mẫu đã chốt, dùng được */
} mau_tof_t;
void mau_tof_xoa(mau_tof_t *m);
void mau_tof_ghi(mau_tof_t *m, float s_cm, uint8_t cam_bien, uint16_t khoang_cach_mm);
uint16_t mau_tof_so_o(const mau_tof_t *m);  /* số đoạn đã ghi (đủ cả 4 ToF) */
/* Số đo nhỏ nhất của mẫu quanh s (+-MTL_CUA_SO đoạn); 0: không có mẫu ở đó. */
uint16_t mau_tof_lay(const mau_tof_t *m, float s_cm, uint8_t cam_bien);
/* Mã kiểm tra của bảng số đo (lưu mẫu vào flash sector 7, chỗ đường lái mẫu cũ không dùng khi chạy theo map). */
uint32_t mau_tof_crc(const mau_tof_t *m);
#define MTL_MA_LUU   0x4D544C33U            /* "MTL3": mẫu ToF lượt 1 trong flash (29/11: MTL2 khi nới khe đường chính; 30/11:
                                              * MTL3 khi dời chỗ xuất phát ra giữa làn, đoạn đầu đường đổi: mẫu cũ bỏ, chạy lại Lượt 1) */

/* Nạp một số đo ToF (mọi ToF, mọi số đo). true: vừa chốt khối, hoặc ước lượng đã dời quá
 * VN_DOI_CM (bên gọi tìm đường quanh nó). goc_x/y: gốc đường trên sân (cm), để chỉ nhận vật
 * trong cột phải. duong / s_xe: đường đang đi và chỗ xe trên đó, để chỉ nhận vật sát đường
 * (NULL: bỏ điều kiện này). mau: mẫu Lượt 1 khi xe đang trên đường chính (NULL: so với map). */
bool vn_nap(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float goc_x_cm, float goc_y_cm,
            const duong_t *duong, float s_xe, const mau_tof_t *mau);
/* Bị chặn sát mà khối đang chốt không giải thích được số đo gần nhất: chốt lại khối ngay ở vật đang
 * chặn (29/11, xe thật: đoán khối ở (135, 33), vật thật chặn ở làn phải, xe lùi rồi lao lại 3 lần). */
/* Chốt khối ngẫu nhiên ở đúng (cx, cy) (hệ xuất phát, cm): vật chặn xe, hoặc vật đặt trên Hub ($CUBE). */
void vn_chot_tai(vat_ngau_t *vn, float cx, float cy);
/* Trả VN_CHAN_KHONG (không làm gì), VN_CHAN_CHOT_LAI (đã chốt lại khối ngẫu nhiên ở vật chặn) hoặc
 * VN_CHAN_KHOI_LECH (30/11: vật chặn gần một khối cố định của map trong khi khối ngẫu nhiên đã chốt ở chỗ
 * khác: đó là khối cố định đặt lệch / xe lệch vị trí; giữ khối đã chốt, thêm vật này vào cu_x/cu_y để tránh). */
#define VN_CHAN_KHONG      0U
#define VN_CHAN_CHOT_LAI   1U
#define VN_CHAN_KHOI_LECH  2U
/* 01/12: điểm (toạ độ sân, cm) nằm trong vùng có thể có khối ngẫu nhiên (các ô làn trái cột phải). */
bool vn_trong_vung(float x_san_cm, float y_san_cm);
/* 01/12 08:20 (LUAT_4_O): ô khối ngẫu nhiên theo luật thi gần (x, y) sân nhất trong bán kính (1 ô trên, 2 ô dưới, 3, 4;
 * 0: không ô nào), ghi tâm ô vào tx, ty nếu khác NULL. */
int luat_o(float x_san_cm, float y_san_cm, float ban_kinh_cm, float *tx, float *ty);
/* Dời khối đang chốt và các khối đã chốt trước về đúng tâm ô khi cách tâm ô <= LUAT_O_GAN_CM (ox, oy: gốc sân). */
void luat_dat_o(vat_ngau_t *vn, float ox, float oy);
/* Đã có khối thuộc một ô luật mà chưa có khối ở ô 4 (khối chắn đường chính cũng tính là ô 4: theo luật chỉ ô 4 chắn
 * đường chính): ô 3 có thể có khối, khe T17-T16 coi như đóng. */
bool luat_dong_khe(const vat_ngau_t *vn, float ox, float oy, const duong_t *duong_chinh);
/* 08:45: tâm ô luật o (1..4), toạ độ sân. */
void luat_o_tam(int o, float *x, float *y);
/* 08:55: khối ước lượng (x, y hệ xuất phát) thuộc ô luật nào (0: không ô nào); kx, ky: chỗ dùng để lập đường (tâm ô nếu
 * thuộc ô, không thì chính ước lượng). Không sửa ước lượng (giữ để giải thích số đo ToF). */
int luat_o_kh(const vat_ngau_t *vn, float x, float y, float ox, float oy, float *kx, float *ky);
/* 08:45: lúc bị chặn: điểm chạm ToF gần nhất (không phải khối cố định) cách tâm một ô <= LUAT_O_DANH_DAU_CM thì nhớ ô đó có khối. */
void luat_danh_dau_cham(vat_ngau_t *vn, const vi_tri_t *vi_tri, const uint16_t tof_mm[4], float ox, float oy);
uint8_t vn_chot_tai_vat_chan(vat_ngau_t *vn, const vi_tri_t *vi_tri, const uint16_t tof_mm[SO_TOF], const uint16_t *mau_mm,
                             float *x_cm, float *y_cm);   /* mau_mm: mẫu lượt 1 của 4 ToF ở chỗ này (NULL: không có) */
/* Lấy ngay chỗ khớp nhất làm khối đã chốt (bỏ ngưỡng chống nhảy): dùng khi bộ an toàn phải phanh
 * vì khối, nghĩa là chỗ đang dùng đã sai. */
void vn_chot_lai(vat_ngau_t *vn);
/* Tâm xe cách hộp khối ngẫu nhiên đã chốt dưới le_cm (nên lùi ra trước khi tìm đường). */
bool vn_qua_gan(const vat_ngau_t *vn, const vi_tri_t *vi_tri, float le_cm);
/* Lùi thẳng tiếp được không: điểm VN_LUI_DUOI_CM sau tâm còn cách mọi khối cố định >= VN_LUI_KHOI_CM. */
bool vn_lui_duoc(const vi_tri_t *vi_tri);
/* Xe đang sát vật (theo chính số đo ToF, không cần ước lượng khối đúng). */
bool vn_tof_sat(const uint16_t tof_mm[4]);
/* Dò chỗ đặt xe theo map: từ số đo ToF trung bình lúc đứng ở vạch xuất phát (theo chỉ số cảm biến,
 * 0xFFFF = không thấy), tìm độ lệch so với chỗ xuất phát chuẩn: ngang dn (+ trái), dọc dd (+ trước),
 * góc dth (rad, + trái). loi_cm: sai số trung bình sau khi khớp. la_mask: bit k = ToF k thấy vật không
 * có trong map (ngắn hơn dự kiến quá XP_MAP_LA_CM). false: không đủ ToF thấy khối để dò. */
bool xp_uoc_luong_map(const uint16_t tof_mm[4], float *dn, float *dd, float *dth, float *loi_cm, uint8_t *la_mask);
/* 29/11: một số đo ToF trong lượt quét tại chỗ lúc xuất phát: góc gyro so với lúc bắt đầu quét (mrad, + trái). */
typedef struct {
    int16_t goc_mrad;
    uint8_t cam_bien;
    uint16_t mm;
} mau_quet_t;
/* Từ lượt quét đó, tìm tư thế lúc bắt đầu quét (hệ xuất phát: chuẩn là (0, 0, XP_HUONG_RAD)) khớp nhất với
 * 17 khối của map. loi_cm: sai số trung bình; so_khop: số đo khớp dưới 2 cm. false: không đủ tin (dùng chỗ chuẩn). */
bool xp_quet_uoc_luong(const mau_quet_t *m, uint16_t n, vi_tri_t *xp, float *loi_cm, uint16_t *so_khop);
/* 29/11: gộp các góc trong (không phải điểm đầu / cuối) cách nhau dưới DD_GOP_GOC_CM thành điểm giữa. Trả số điểm mới. */
uint8_t dd_gop_goc(diem_duong_t *d, uint8_t n);
/* 29/11: tốc độ xoay tại chỗ êm: theo độ lệch hướng, đổi dần từ w_truoc (rad/s) trong dt giây. */
float xoay_em(float w_truoc, float sai_huong_rad, float dt);
/* Tốc độ trần theo vùng: trên đường chính ở ô 1-3 (sân x < VN_X_NHANH_CM) chạy nhanh hơn CRUISE. */
float vn_toc_do_vung(float cruise_cms, bool tren_duong_chinh, float san_x_cm);
/* Số đo này là chính khối ngẫu nhiên đã chốt. */
bool vn_giai_thich(const vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm);

/* Định vị lại bằng tường: khi cả hai tia chéo thấy tường hai bên trong cửa sổ khoảng
 * hở vuông góc (TOF_TUONG_TOI_THIEU_MM..MAX_MM) và xe không đang quay (|omega| <=
 * TOF_CANH_LAI_OMEGA_TOI_DA), đẩy nhẹ vi_tri_vao_ra về giữa hành lang theo trục ngang
 * của xe một đoạn TOF_CANH_LAI_HE_SO * độ lệch * dt. Trả về true khi có đẩy. Gọi ở mỗi
 * bước bám đường với khoảng cách chéo mới nhất; khoảng cách nào khối cố định giải
 * thích được thì đưa vào là TOF_NGOAI_TAM (khối không phải tường). */
/* Dùng 2 ToF chéo đo vật hai bên để kéo vị trí xe về giữa hành lang. */
bool tof_canh_tuong_buoc(const tia_tof_t *tia, vi_tri_t *vi_tri_vao_ra, float dt);

#endif

/* ===================================================================== */
/* LỚP AN TOÀN (phanh, lùi, thử lại)  (file gốc: control/safety_guard.h) */
/* ===================================================================== */

/* Các phản xạ an toàn cứng, được quyền đè bộ bám đường. - Vạch: ngắt canh gác ADC
 * phanh động cơ ngay khi mắt dò vạch vượt ngưỡng vạch. Nhịp 1 kHz xác nhận, rồi lùi
 * lại và xoay mũi xe vào trong, ra xa vạch. - Khối: số đo ToF quá gần - hoặc gần mà
 * không có trên bản đồ - làm xe dừng; nếu đường vẫn bị chặn thì lùi và thử lại một số
 * lần có giới hạn. */
#ifndef AN_TOAN_H
#define AN_TOAN_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    AT_LENH_KHONG = 0,     /* bộ bám đường đang điều khiển */
    AT_LENH_PHANH,
    AT_LENH_VAN_TOC,     /* chạy bánh theo tốc độ trả về */
} lenh_an_toan_t;

/* Khởi tạo lớp an toàn. */
void an_toan_khoi_dong(void);
/* Bật/tắt phanh khi chạm vạch và khi ToF thấy vật lạ. */
void an_toan_bat(bool dong, bool tof);
/* Bị ToF chặn: lùi thử lại chừng này lần rồi mới bỏ cuộc (mặc định AT_TOF_SO_LAN_THU). */
void an_toan_dat_so_lan_thu_tof(uint8_t n);
/* Xoá trạng thái an toàn (bắt đầu lượt mới). */
void an_toan_dat_lai(void);                 /* xoá trạng thái và bộ đếm */

/* Gọi trong ngắt chạm vạch: phanh ngay lập tức. */
void an_toan_ngat_vach(void);              /* ngắt canh gác ADC */
/* Gọi mỗi 1 ms: chạy máy trạng thái phanh - lùi - thử lại. */
void an_toan_nhip_1khz(bool trai_tren_vach, bool phai_tren_vach);
/* Có lệnh phanh khẩn đang chờ thực hiện không. */
bool an_toan_cho_phanh(void);         /* đang giữ một lần chạm vạch chưa xác nhận */
/* Lớp an toàn có đang giành quyền bánh xe không (phanh / lùi / xoay). */
lenh_an_toan_t an_toan_lenh(float *v_trai, float *v_phai);

/* Khoảng cách mới nhất từ vòng lặp chính (0xFFFF = không thấy vật / không có cảm biến). */
/* Khoảng dừng của ToF chéo thay cho TOF_DUNG_MM, 0 = quay về TOF_DUNG_MM. */
void an_toan_dat_dung_cheo(uint16_t mm);
/* Ngưỡng phanh cứng của 2 ToF trước thay cho TOF_DUNG_MM, 0 = quay về TOF_DUNG_MM. */
void an_toan_dat_dung_truoc(uint16_t mm);
/* Đưa số đo ToF vào lớp an toàn (quá gần thì phanh). */
void an_toan_cap_nhat_tof(const uint16_t khoang_cach_mm[], uint8_t dem);
/* Bên gọi biết bản đồ: đánh dấu cảm biến có tia chạm gần mà khối cố định không giải
 * thích được. Gọi trước an_toan_cap_nhat_tof(). */
/* Báo có vật lạ (không thuộc 17 khối) ở gần. */
void an_toan_tof_vat_la(uint8_t cam_bien, bool dong_lai);

/* Lớp an toàn đang can thiệp không. */
bool     an_toan_dang_giu_banh(void);
/* Số lần chạm vạch trong lượt. */
uint16_t an_toan_so_lan_vach(void);
/* Số lần ToF phải phanh trong lượt. */
uint16_t an_toan_so_lan_tof(void);
/* Đã thử lùi 3 lần mà vẫn bị chặn (cần tìm đường khác). */
bool     an_toan_tof_bo_cuoc(void);       /* vẫn bị chặn sau mọi lần thử lại */
/* Chạm vạch 3 lần liên tiếp (dừng hẳn). */
bool     an_toan_vach_bo_cuoc(void);      /* chạm vạch quá số lần thử */
/* Trạng thái hiện tại của lớp an toàn. */
uint8_t  an_toan_trang_thai(void);             /* trạng thái bên trong, chỉ để gửi telemetry */

#endif

/* ===================================================================== */
/* LÁI MẪU RỒI CHẠY LẠI  (file gốc: navigation/path_rec.h) */
/* ===================================================================== */

/* Đường lái mẫu: trong lúc người điều khiển lái Lượt 1 bằng tay cầm, cứ mỗi
 * LAI_MAU_BUOC_CM giữ lại một điểm odometry. lai_mau_dung_duong() biến bản ghi thành
 * đường mà bộ bám đường đi theo được ngay, không cần bản đồ và không cần nạp lại: xe
 * chạy lại đúng những gì nó đã đi, đo bằng chính odometry đã ghi. */
#ifndef LAI_MAU_H
#define LAI_MAU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define LAI_MAU_SO_DIEM_TOI_DA     512U    /* 10 m với bước 2 cm; Lượt 1 dài khoảng 3 m */
#define LAI_MAU_BUOC_CM 2.0f
#define LAI_MAU_TOF_KHONG 255U   /* đơn vị 2 mm trong anh_lai_mau_t.tof; không có gì đủ gần để dùng */

/* Những gì còn lại sau khi mất điện: đường đã dựng và số đo ToF tại từng điểm của nó. */
#define LAI_MAU_TOF_TRUOC_TRAI 2U
#define LAI_MAU_TOF_TRUOC_PHAI 3U
typedef struct {
    diem_duong_t diem[LAI_MAU_SO_DIEM_TOI_DA];
    uint8_t   tof[4][LAI_MAU_SO_DIEM_TOI_DA];  /* chéo trái, chéo phải, trước trái, trước phải */
} anh_lai_mau_t;

/* Bắt đầu ghi đường khi đang lái tay (Lượt 1). */
void lai_mau_bat_dau(void);       /* quên bản ghi, không quên đường đã dựng gần nhất */
/* Dừng ghi. */
void lai_mau_dung(void);
/* Có đang ghi đường không. */
bool lai_mau_dang_dung(void);
/* Giữ cùng với điểm kế tiếp được nạp. */
/* Gắn số đo ToF hiện tại vào điểm đang ghi. */
void lai_mau_dat_tof(uint16_t trai_mm, uint16_t phai_mm, uint16_t truoc_trai_mm, uint16_t truoc_phai_mm);
/* Ghi thêm 1 điểm (mỗi 2 cm) kèm số đo ToF. */
void lai_mau_nap_diem(float x_cm, float y_cm);
/* Số điểm đã ghi. */
uint16_t lai_mau_so_diem(void);
/* Mảng các điểm đã ghi. */
const diem_duong_t *lai_mau_diem(void);

/* Làm mượt và lấy mẫu lại bản ghi. Trả NULL nếu thành công, nếu không thì trả lý do bị
 * từ chối; bản ghi bị từ chối thì đường cũ vẫn giữ nguyên. */
/* Làm mượt đường vừa ghi và lưu vào flash. */
const char *lai_mau_dung_duong(void);
/* Đường lái mẫu đã lưu (NULL nếu chưa có - khi đó xe dùng golden path). */
const duong_t *lai_mau_duong(void);   /* NULL cho tới khi đã dựng hoặc nạp một đường */

/* Ảnh dữ liệu đường (để lưu flash). */
const anh_lai_mau_t *lai_mau_anh(void);
/* Mã kiểm tra dữ liệu đường. */
uint32_t lai_mau_crc(const anh_lai_mau_t *anh);
/* Nạp đường đã lưu từ flash lúc khởi động. */
bool lai_mau_nap_flash(const anh_lai_mau_t *anh, uint16_t n, uint32_t crc);
/* Xoá đường đã lưu. */
void lai_mau_xoa(void);

/* Chạy lại, một mẫu chéo tại quãng đường s: cần dịch odometry bao xa (cm, + = trái) để
 * khớp với số đo của cảm biến này ở đây lúc lái mẫu. Trả 0 khi số đo lái mẫu và số đo
 * hiện tại không đáng tin. */
float lai_mau_sua_ngang_tof(uint8_t ben, float s_cm, uint16_t khoang_cach_mm);

/* Chạy lại, một mẫu phía trước (LAI_MAU_TOF_TRUOC_TRAI/R) tại quãng đường s: cần dịch
 * odometry dọc theo xe bao xa (cm, + = tiến). Chỉ ở chỗ số đo lái mẫu đang tiến dần
 * tới một mặt vật thẳng phía trước; chỗ khác trả 0. */
/* So ToF trước với lúc lái mẫu để sửa lệch dọc (đi thiếu / thừa). */
float lai_mau_sua_doc(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm);

/* Đang đứng ở vạch xuất phát, số đo hiện tại theo thứ tự của anh_lai_mau_t.tof (chéo
 * trái, chéo phải, trước trái, trước phải): xe đang đứng lệch bao nhiêu so với lúc lái
 * mẫu, + = trái / tiến, cm. Trả về đã tìm được độ lệch nào trong hai. */
#define LAI_MAU_LECH_NGANG 1U
#define LAI_MAU_LECH_DOC 2U
#define LAI_MAU_LECH_DOC_CHAC 4U   /* hai ToF trước cùng thấy và khớp nhau: độ lệch dọc đáng tin */
uint8_t lai_mau_lech_cho_dat_xe(const uint16_t hien_thoi_mm[4], float *ngang_cm, float *doc_cm);

/* Một ToF phía trước đọc được số này tại quãng đường s: true khi lúc lái mẫu không
 * thấy gì giống vậy quanh đây, tức là vật mới chứ không phải thứ đường đã đi ngang. */
/* ToF trước thấy vật mà lúc lái mẫu không có (vật mới chắn đường). */
bool lai_mau_vat_la_phia_truoc(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm);
/* Như trên nhưng tự chọn độ giống (mm): khác mọi số đo Lượt 1 quanh s hơn giong_mm. */
bool lai_mau_khac_lan1(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm, int giong_mm);
/* Số đo này gần hơn mọi số đo Lượt 1 quanh s ít nhất hon_mm: xe đang sát vật hơn lúc dạy. */
bool lai_mau_gan_hon_lan1(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm, int hon_mm);

/* Bị chặn ngay phía trước trên đường lái mẫu tại quãng đường s. Né về phía nào: +1
 * trái, -1 phải, 0 không đủ chỗ. Xe đọc xa hơn so với lúc lái mẫu là đã trôi về phía
 * bên kia, nên né về phía đường; nếu không thì né sang bên rộng hơn. */
/* Chọn đi vòng bên trái hay bên phải vật chắn. */
int lai_mau_ben_ne(float s_cm, uint16_t trai_mm, uint16_t phai_mm);

/* Đường gấp khúc vòng qua điểm chạm (hx, hy) cho xe ở (x, y, th): ra bên cạnh điểm
 * chạm, vượt qua nó, rồi nhập lại đường lái mẫu. Ghi LAI_MAU_NE_SO_DIEM điểm theo mm
 * và quãng đường để chạy tiếp. false: không còn đoạn đường lái mẫu nào để nhập, hoặc
 * đường vòng sẽ đi xa đường lái mẫu hơn hàng rào cho phép. */
#define LAI_MAU_NE_SO_DIEM 4U
bool lai_mau_duong_ne(float x, float y, float th, float hx, float hy, int ben,
                          diem_duong_t dong[LAI_MAU_NE_SO_DIEM], float *s_nhap_lai_cm);

/* Né khi tới gần: chọn hướng theo cảm biến nào đang thấy vật (số đo mm của 4 ToF).
 * +1 né trái, -1 né phải, 0 không né được (không có gì phía trước, hoặc kẹt cả hai
 * bên / cả 4 ToF cùng thấy). Xem bảng trường hợp trong lai_mau.c. */
int lai_mau_chon_ben_gan(uint16_t cheo_trai, uint16_t truoc_trai, uint16_t truoc_phai, uint16_t cheo_phai);

/* Bộ "luồn" qua vật khi tới gần: điều khiển bánh trực tiếp theo ToF, không dùng đường vẽ
 * sẵn. Các pha: lùi -> xoay ra -> đi ngang -> xoay về -> chạy qua (giữ khoảng cách bằng
 * ToF chéo phía vật) -> xong (bên gọi nhập lại đường dạy). Hàm thuần, không đụng phần
 * cứng: kiem_thu/test_luon.c chạy nó trong mô phỏng thân xe + tia ToF + khối 10 cm. */
typedef enum {
    LUON_KHONG = 0,
    LUON_LUI,
    LUON_XOAY_RA,
    LUON_DI_NGANG,
    LUON_XOAY_VE,
    LUON_VUOT,
    LUON_VE,       /* chéo về đường dạy tới khi còn lệch < LUON_VE_XONG_CM */
    LUON_XOAY_LUI, /* đi ngang bị chặn: xoay về hướng đường rồi lùi xa hơn, thử lại */
    LUON_XONG,
    LUON_THAT_BAI,
} pha_luon_t;

typedef struct {
    pha_luon_t pha;
    int ben;                  /* +1 né trái, -1 né phải */
    float x0, y0, th0;        /* điểm đường dạy chỗ bắt đầu và hướng đường ở đó: đường mốc */
    float t;                  /* thời gian trong pha hiện tại, s */
    float vuot_tu;            /* quãng dọc đường lúc bắt đầu chạy qua, cm */
    float ngang;              /* đích đi ngang, cm, lệch có dấu so với đường mốc (+ = trái) */
    float doc_lui;            /* quãng dọc lúc bắt đầu lùi, < -1e8 khi chưa ghi */
    float con_lai;            /* đường dạy còn bao nhiêu cm sau điểm mốc */
    uint8_t dem_moi;          /* số bước liền ToF trước thấy vật mới phía trước */
    uint8_t so_lan_doi;       /* đã đổi hướng luồn mấy lần vì gặp vật mới */
    float lui_them;           /* lần lùi này phải lùi ít nhất chừng này, cm */
    bool da_lui_them;         /* đã dùng lần lùi xa khi đi ngang bị chặn */
    float mat_dau;            /* quãng dọc lúc hết thấy vật, < -1e8 khi chưa */
    bool da_thay;             /* lúc chạy qua đã thấy vật bên cạnh */
} luon_t;

/* Bắt đầu luồn từ (x, y) với th_duong = hướng đường dạy tại đó, né sang bên `ben`. */
/* ngang_cm: đi ngang tới lệch đường chừng này (LUON_NGANG_CM hoặc LUON_NGANG_HAI_TRUOC_CM). */
/* (x, y): điểm đường dạy ngay chỗ xe dừng (không phải vị trí xe), con_lai_cm: đường dạy
 * còn bao nhiêu sau điểm đó. */
void lai_mau_luon_bat_dau(luon_t *l, float x, float y, float th_duong, int ben, float ngang_cm, float con_lai_cm);
/* Một bước (dt giây): vị trí xe và 4 số đo ToF (mm, 0xFFFF = không thấy) -> lệnh v
 * (cm/s), w (rad/s, + = rẽ trái). Trả pha sau bước này (LUON_XONG / LUON_THAT_BAI là kết thúc). */
pha_luon_t lai_mau_luon_buoc(luon_t *l, float x, float y, float th, const uint16_t tof_mm[4], float dt,
                             float *v, float *w);

#endif

/* ===================================================================== */
/* TÌM ĐƯỜNG A* TRÊN CHIP (giao diện C)  (file gốc: navigation/nav_bridge.h) */
/* ===================================================================== */

/* Cầu nối C sang bộ tìm đường A* viết bằng C++17 (ranh giới extern "C" của bản build
 * trộn C/C++). Ứng dụng chỉ gọi từ vòng lặp chính - không bao giờ từ ngắt điều khiển 1
 * kHz. Hệ toạ độ: cm của SÂN, x 0..180, y 0..120. Đổi từ hệ toạ độ xuất phát: sân =
 * xuất phát + g_goc_duong_tren_san (0.1f * mm). */
#ifndef CAU_NOI_ASTAR_H
#define CAU_NOI_ASTAR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DD_SAN_RONG_CM   180.0f
#define DD_SAN_CAO_CM   120.0f
#define DD_NOI_RONG_CM   4.0f       /* lề nửa bề rộng xe quanh vật cản */
#define DD_NUA_KHOI_CM 5.0f       /* các khối cố định cỡ 10 x 10 cm */
#define DD_DANH_DAU_TOF_CM  7.0f       /* hình tròn đánh dấu cho một điểm ToF lạ */
#define DD_DICH_TRONG_Y_CM 10.0f  /* một hàng trống phía trên mép nam đã nới rộng (DD_LE_BIEN_CM + 2) */
#define DD_LE_BIEN_CM   8.0f       /* 29/11: tâm xe cách biên sân và ô giữa chữ U: nửa thân 4,6 + băng dính 1,7 + 1,7
                                    * (4 cm cũ cho đường vòng chạy dọc y = 114, thân xe đè lên vạch biên trên) */
#define DD_SO_DIEM_TOI_DA       128        /* == astar::kSoDiemToiDa (kiểm tra trong tim_duong_astar.cpp) */

typedef struct {
    uint8_t n;
    float   x_cm[DD_SO_DIEM_TOI_DA];
    float   y_cm[DD_SO_DIEM_TOI_DA];
} ds_diem_den_t;

/* Xoá bản đồ chiếm chỗ: viền sân và phần giữa chữ U (nới rộng DD_NOI_RONG_CM), rồi vẽ
 * lại 17 khối cố định đã công bố. Gọi ở mỗi lần bat_dau_chay mới; các điểm ToF đánh
 * dấu thêm sẽ cộng dồn lên cho tới lần xoá sau. */
/* Xoá lưới tìm đường, đánh dấu lại tường và 17 khối. */
void luoi_dat_lai(void);

/* Chặn một vật vuông (khối cố định), phần nới rộng cộng ở đây. */
void luoi_chan_khoi_cm(float tam_x_cm, float tam_y_cm);

/* Đánh dấu vật cản động từ một điểm ToF không giải thích được (hình tròn, phần nới
 * rộng đã tính sẵn trong DD_DANH_DAU_TOF_CM). */
void luoi_danh_dau_tof_cm(float cham_x_cm, float cham_y_cm);

/* A* từ điểm đầu tới đích (cm của sân). Thành công thì ra nhận đường gấp khúc đã kéo
 * thẳng (đúng điểm đầu, tâm các ô góc, đúng điểm đích). false = không có đường hoặc
 * vượt một ngân sách nào đó - bên gọi giữ cách xử lý cũ (phục hồi). Điểm đầu hoặc đích
 * nằm dưới hàng trống đầu tiên được nối vào đường qua điểm ở DD_DICH_TRONG_Y_CM cùng
 * x. Chỉ gọi từ vòng lặp chính. */
bool luoi_tim_duong_cm(float dau_x_cm, float dau_y_cm, float dich_x_cm, float dich_y_cm,
                      ds_diem_den_t *ra);

/* RAM mà bộ tìm đường dùng (bản đồ chiếm chỗ + vùng nháp), để báo trong $STAT. */
uint16_t luoi_so_byte_ram(void);

/* Chặn một khối vuông 10 cm với lề nới noi_cm (tâm xe phải cách mặt khối chừng này). */
void luoi_chan_khoi_noi_cm(float tam_x_cm, float tam_y_cm, float noi_cm);
/* 01/12 10:55: true: luoi_chan_khoi_noi_cm nới bo góc (khe chéo giữa hai góc khối thông được); false: nới hình vuông. */
void luoi_bo_goc(bool bat);
/* 01/12 11:05: true: cong_lan_tao không dùng lối vào thẳng làn (CONG_VT_*), chỉ góc ngoài CONG_LAN_VAO_X_CM. */
void cong_lan_cam_vt(bool cam);
/* 01/12 11:10: như cong_lan_cam_vt nhưng chỉ cho lần tìm đường đang làm (đặt lại mỗi lần). */
void cong_lan_vt_tam(bool cam);

/* A* tới từng đích trong danh sách, giữ đường ngắn nhất. false: không đích nào tới được. */
bool luoi_tim_duong_nhieu_dich_cm(float dau_x_cm, float dau_y_cm, const float *dich_x_cm, const float *dich_y_cm,
                                  uint8_t so_dich, ds_diem_den_t *ra);

/* 30/11: như trên, nhưng bắt đầu bằng đoạn thẳng VN_DAN_CM theo hướng xe huong_rad (nếu đoạn đó trống và
 * đường sau nó không quay ngược), để đường mới không bắt xe đứng xoay tại chỗ. Không được thì như trên. */
bool luoi_tim_duong_theo_huong_cm(float dau_x_cm, float dau_y_cm, float huong_rad, const float *dich_x_cm,
                                  const float *dich_y_cm, uint8_t so_dich, ds_diem_den_t *ra);
/* 01/12: cổng T17-T16 (cau_hinh.h CONG_*). Pha: */
enum { CONG_KHONG = 0, CONG_TOI, CONG_XOAY, CONG_DO, CONG_LUI, CONG_TIEN, CONG_QUA, CONG_XONG,
       CONG_LAN };               /* 01/12 06:50 (CONG_LIEN): đường đi thẳng một làn qua khe, không dừng */
typedef struct {
    uint8_t pha, dem, sau_xoay;
    float huong;                 /* hướng đích khi xoay (rad, hệ đường) */
    float x0, y0, quang;         /* điểm bắt đầu lùi / đi chéo, quãng đi chéo (cm) */
    float t_s, tong_mm;          /* đứng đo: thời gian, tổng số đo */
    uint16_t so_mm;
    float xc, x16;               /* tâm khe, mặt trái T16 (x sân, cm) */
    float sua_x;                 /* CONG_SUA_VI_TRI: bên gọi cộng chừng này vào x odometry khi rời pha DO (cm, 0 = không) */
} cong_t;
/* Một nhịp của cổng ở các pha tự lái (XOAY, DO, LUI, TIEN): ra v, w. Trả về false khi cổng không tự lái
 * (TOI / QUA / ...); vừa chuyển sang QUA thì *vao_qua = true (bên gọi lập đường thẳng xuống ở x = c->xc). */
bool cong_buoc(cong_t *c, const vi_tri_t *vi_tri, uint16_t mm_cheo_trai, float ox, float oy, float w_truoc, float dt, float *v, float *w,
               bool *vao_qua);
/* Bắt đầu pha xoay thẳng xuống (xe vừa tới điểm đứng). */
void cong_bat_dau_xoay(cong_t *c);
/* 01/12: qua khe bằng ToF (CONG_LUON_*): tốc độ quay giữ hướng thẳng xuống và căn giữa theo hai ToF chéo. */
float cong_qua_w(const vi_tri_t *vi_tri, const uint16_t tof_mm[4]);
/* Độ lệch căn giữa (mm, + = cần sang trái xe) từ 4 ToF; false: không ToF nào thấy mặt khối gần (không biết lệch). */
bool cong_qua_lech(const uint16_t tof_mm[4], float *lech_ra);
/* 01/12 07:10: bị chặn trong làn qua khe: từ ToF gần nhất (điểm chạm, toạ độ sân) suy ra x xe tưởng sai bao nhiêu
 * (mặt phải T17 / T15 ở x 150, mặt trái T16 ở x 170). Trả lượng cộng vào x của xe (cm), 0: không suy ra được. */
float cong_lan_sua_x(const vi_tri_t *vi_tri, const uint16_t tof_mm[4], float ox, float oy);
/* 01/12 06:50 (CONG_LIEN): A* từ (x, y, hướng) tới đầu làn (CONG_X_CM, CONG_LAN_TREN_Y_CM), nối thêm điểm cuối làn thẳng
 * xuống (CONG_X_CM, CONG_RA_Y_CM); toạ độ sân, cm. false: không tới được đầu làn. */
bool cong_lan_tao(float x_cm, float y_cm, float huong_rad, ds_diem_den_t *ra);
float cong_do_dai_cm(const ds_diem_den_t *d);
/* 01/12 07:50: đường đi thẳng xuống làn từ (x, y) sân: lệch x làn và còn trên T16 thì về x làn trước (CONG_LAN_CAN_*).
 * Ghi điểm vào xs, ys (ít nhất 3 chỗ), trả số điểm (2 hoặc 3). */
uint8_t cong_lan_thang(float x_cm, float y_cm, float *xs, float *ys);
/* 01/12 07:50: khoảng cách nhỏ nhất (cm) từ đường (từ s_tu tới cuối, tâm xe) tới mặt khối 10 x 10 tâm (cx, cy);
 * cùng hệ toạ độ với đường. */
float vn_khe_duong(const duong_t *duong, float s_tu, float cx, float cy);
/* Xe (toạ độ xuất phát + gốc ox, oy) đang trong làn qua khe và hướng gần thẳng xuống: lái theo cong_qua_w. */
bool cong_trong_lan(const vi_tri_t *vi_tri, float ox, float oy);
/* Đường A* (toạ độ sân, cm) có đi qua khe giữa T17 và T16 không. */
bool cong_duong_qua_khe(const ds_diem_den_t *wp);
/* x sân của tâm khe, từ số đo ToF chéo trái (mm, 0 = không có) khi xe đứng nhìn xuống; ox = gốc đường trên sân. */
float cong_tam_x(const vi_tri_t *vi_tri, uint16_t mm_cheo_trai, float ox, float oy, float *x16_ra, bool *thay_ra);

#ifdef __cplusplus
}
#endif

#endif /* CAU_NOI_ASTAR_H */

/* ===================================================================== */
/* NÚT BẤM VÀ LED  (file gốc: app/ui.h) */
/* ===================================================================== */

/* Giao diện hai nút: nhận dạng thao tác bấm và LED trạng thái. Nút được đọc qua tầng
 * chip (chiều tín hiệu của chân được xử lý ở đó), nên phần này không bao giờ tự đụng
 * vào chân. Không có gì phải chờ: kiểu nháy LED lấy từ bộ đếm pha theo mili giây và sự
 * kiện nút được tiêu thụ khi đọc, nên máy trạng thái 10 Hz không bao giờ bỏ sót hay
 * lặp một sự kiện. */
#ifndef NUT_BAM_LED_H
#define NUT_BAM_LED_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { NUT_CHAY = 0, NUT_CHE_DO = 1, SO_NUT } nut_bam_t;

/* Thời gian các thao tác bấm, mili giây. */
#define NUT_CHONG_DOI_MS     10U    /* chống dội nhanh 10 ms */
#define NUT_BAM_NGAN_TOI_THIEU_MS    10U    /* bấm ngắn tối thiểu 10 ms */
#define NUT_BAM_NGAN_TOI_DA_MS    1000U  /* cửa sổ rộng 1,0 s cho người bấm */
#define NUT_GIU_LAU_MS   500U   /* giữ 500 ms: khởi động chạy nhanh gọn chỉ bằng nút */

/* Gọi mỗi mili giây một lần từ vòng lặp chính. */
/* Gọi mỗi 1 ms: chống dội nút, nhận bấm ngắn / giữ lâu, nháy LED. */
void nut_cap_nhat(void);

/* Bấm ngắn: nhấn và nhả trong khoảng
 * NUT_BAM_NGAN_TOI_THIEU_MS..NUT_BAM_NGAN_TOI_DA_MS. Sự kiện bị tiêu thụ khi đọc, nên
 * mỗi lần bấm chỉ báo đúng một lần. */
/* Vừa bấm ngắn rồi nhả. */
bool nut_bam_ngan(nut_bam_t b);
/* Giữ lâu: nút đã được giữ ít nhất NUT_GIU_LAU_MS. Sự kiện báo ngay khi nút vẫn đang
 * được giữ. */
/* Vừa giữ nút đủ 0,5 s. */
bool nut_giu_lau(nut_bam_t b);
/* Chính lần nhấn (đã chống dội), bị tiêu thụ khi đọc: phản ứng ngay lúc nhấn xuống, ví
 * dụ dừng khẩn. */
bool nut_vua_nhan(nut_bam_t b);
/* Nút đang được giữ ngay lúc này (đã chống dội). */
bool nut_dang_bam(nut_bam_t b);
/* Bỏ mọi sự kiện đang chờ: dùng khi đổi trạng thái làm chúng hết hiệu lực. */
/* Xoá các sự kiện nút chưa xử lý. */
void nut_xoa_su_kien(void);

/* ---- LED ------------------------------------------------------------------- Một
 * LED, vài kiểu nháy có tên. nut_cap_nhat() làm mới chúng; ở đây không có gì phải chờ. */
typedef enum {
    LED_KIEU_TAT = 0,
    LED_KIEU_SANG_LIEN,        /* sáng liên tục: sẵn sàng */
    LED_KIEU_NHIP_TIM,    /* sáng 100 ms / tắt 900 ms: đang chạy */
    LED_KIEU_NHAY_NHANH,       /* 100 / 100 ms (5 Hz): đang hiệu chuẩn */
    LED_KIEU_NHAY_RAT_NHANH,  /* 50 / 50 ms (10 Hz): lỗi */
    LED_KIEU_DEM_NGUOC,    /* 400 / 100 ms: chờ xuất phát, sáng là chính */
} kieu_nhay_led_t;

#define LED_DEM_TOI_DA 24U   /* sân có 24 vạch chia phần */

/* Chọn kiểu nháy LED. */
void led_kieu_nhay(kieu_nhay_led_t p);
/* LED nháy đều. */
void led_nhay(uint16_t sang_ms, uint16_t tat_ms);   /* thời gian tự đặt */
/* LED sáng liên tục. */
void led_sang_lien(bool on);
/* Nháy N lần + nghỉ 1 s, lặp lại cho tới khi đặt kiểu khác. */
/* LED nháy N lần rồi nghỉ (báo số vạch chia phần...). */
void led_dem(uint8_t n);
/* Một lượt nháy N lần + nghỉ 1 s, rồi quay về kiểu nháy nền. */
/* LED nháy N lần một lượt. */
void led_dem_mot_lan(uint8_t n);
/* Ép nháy rất nhanh (pin / dừng khẩn) đè lên kiểu nháy nền. */
void led_bao_loi(bool on);

#endif

/* ===================================================================== */
/* MÁY TRẠNG THÁI  (file gốc: app/app_fsm.h) */
/* ===================================================================== */

/* Máy trạng thái thi đấu.
 * 
 *   SẴN SÀNG ──START──▶ CHỜ XUẤT PHÁT ──▶ CHẠY ──▶ VỀ ĐÍCH
 *     │ MODE                               │ nút / nhấc xe / bị chặn
 *     ▼                                    ▼
 *   HIỆU CHUẨN (tại sân)               PHỤC HỒI ──START──▶ CHỜ XUẤT PHÁT
 *     │ giữ MODE                           │
 *     └── 2 s gyro + 2 s vạch ──▶ SẴN SÀNG
 * 
 * SẴN SÀNG là lúc xe đứng chờ trước khi chạy: nó tự học độ lệch gyro và độ sáng nền, nên chỉ cần chạm START.
 * Hai nút và một LED là đủ cho cả cuộc thi:
 *   START  bấm ngắn - bắt đầu chạy (chờ một chút rồi đi)
 *   MODE   bấm ngắn - chọn vạch chia phần để xuất phát (LED đếm số)
 *   MODE   giữ lâu  - hiệu chuẩn tại chỗ (độ lệch gyro, rồi ngưỡng vạch)
 *   nút bất kỳ      - dừng khẩn khi đang chạy
 * (Trên xe thật SW4 đã hỏng, nên SW3 gánh các chức năng này - xem may_trang_thai.c.) */
#ifndef MAY_TRANG_THAI_H
#define MAY_TRANG_THAI_H

/* Khởi động phần ứng dụng: cảm biến, nhịp 1 kHz, Bluetooth, nạp tham số và đường lái mẫu, bật watchdog. */
void khoi_dong_ung_dung(void);
/* Vòng lặp chính: đọc cảm biến, xử lý lệnh Hub, mỗi 10 ms chạy máy trạng thái. */
void vong_lap_chinh(void);

#endif

/* ===================================================================== */
/* KẾ HOẠCH LƯỢT 2: BẢN ĐỒ VẬT CẢN DỌC ĐƯỜNG DẠY + TÌM ĐƯỜNG NGẮN NHẤT  (ke_hoach.c) */
/* ===================================================================== */
/* Lượt 2 không chép y đúc Lượt 1 nữa. Đường dạy chỉ là "trục": mọi thứ được đo theo
 * toạ độ (s = quãng dọc đường dạy, d = lệch ngang có dấu, + = trái).
 *   1. Bản đồ: mỗi số đo của 4 ToF đánh dấu ô chạm vào lưới (s, d) ô 2 x 2 cm, và xoá
 *      các ô tia bay qua mà không chạm (vật bị nhấc đi / chân người đi qua). Nhìn thấy
 *      bao nhiêu vật cũng được, cùng lúc.
 *   2. Tìm đường: quy hoạch động (tràn ngược từ đích, cùng họ với flood fill / Dijkstra)
 *      trên lưới (s, d, hướng) trong 150 cm phía trước: chi phí = độ dài + lệch khỏi đường
 *      dạy + đổi hướng + đi sát vật. Thân xe được xét theo đúng hướng lúc đi chéo. Không
 *      ô nào ra ngoài hàng rào quanh đường dạy (thay cho vạch biên mà ToF không thấy).
 *   3. Bên gọi (may_trang_thai.c) làm mượt đường ra và cho Pure Pursuit bám; tính lại
 *      mỗi KH_CHU_KY_MS hoặc ngay khi bản đồ đổi.
 * Hàm thuần, không đụng phần cứng: kiem_thu/test_ke_hoach.c chạy cả lượt trong mô phỏng. */
#ifndef KE_HOACH_H
#define KE_HOACH_H

#define KH_O_CM          2.0f    /* cạnh ô bản đồ */
#define KH_SO_HANG       512     /* hàng theo s: 10 m đường dạy */
#define KH_COT_GIUA      11      /* cột của d = 0 */
#define KH_SO_COT        23      /* d = -22 .. +22 cm */
#define KH_DIEM_TOI_DA   64      /* đỉnh đường gấp khúc trả ra */
#define KH_LA_VAT        0x80U   /* bit trạng thái của ô: đang là vật */
#define KH_THAY_THAT     0x40U   /* bit: tia ToF đã chạm đúng ô này (không chỉ là bề dày giả định) */
#define KH_DA_XEM        0x20U   /* bit: đã có tia bay qua hoặc chạm ô này */
#define KH_CAM           0x10U   /* bit: chỗ xe đã thử mà không lọt, cấm đi lại (tia ToF không xoá) */
#define KH_MOI           0x08U   /* bit: ô có điểm chạm của vật MỚI (Lượt 1 không thấy). Ô vật không có bit này là
                                  * vật cũ: trên vệt Lượt 1 bỏ qua (xe đã đi qua an toàn), lệch ra thì phải tránh */
#define KH_DEM           0x07U   /* 3 bit thấp: độ tin có vật 0..KH_CHAM_TOI_DA (<= 7) */

typedef struct {
    const duong_t *duong;               /* đường dạy */
    float dai_cm;                       /* chiều dài đường dạy */
    uint16_t so_hang;
    uint8_t o[KH_SO_HANG][KH_SO_COT];   /* độ tin có vật: >= KH_NGUONG_VAT là vật */
    bool da_doi;                        /* có ô đổi trạng thái vật / trống từ lần tìm trước */
    uint16_t so_o_vat;                  /* đếm để báo */
    uint8_t so_lan_cam;                 /* số lần đã cấm một khe không lọt (kh_cam_truoc) */
    /* Bản đồ Lượt 1 (kh_nap_lan1): bit = có vật Lượt 1 trong KH_LAN1_NOI_CM quanh ô này. Điểm
     * chạm Lượt 2 rơi vào ô có bit là vật cũ, ngoài ra là vật mới (kh_vat_moi). */
    uint8_t lan1[KH_SO_HANG][(KH_SO_COT + 7) / 8];
    bool co_lan1;
} ban_do_kh_t;

typedef struct {
    diem_duong_t diem[KH_DIEM_TOI_DA];  /* đường gấp khúc theo mm, điểm đầu ở chỗ xe */
    uint16_t n;
    bool tren_duong_day;                /* đường tốt nhất là chính đường dạy: bám nó luôn */
    bool toi_dich;                      /* đường ra chạm cuối đường dạy */
    float lech_max_cm;                  /* lệch xa nhất khỏi đường dạy trên đường ra */
    bool bo_gia_dinh;                   /* chỉ có đường khi bỏ bề dày giả định sau mặt vật */
    bool hep;                           /* chỉ có đường khi chấp nhận khe vừa đủ thân xe: chạy thật chậm */
    bool dang_thu;                      /* kh_tim false nhưng còn lớp nới để thử: đứng yên, gọi lại ngay */
} ket_qua_kh_t;

void kh_bat_dau(ban_do_kh_t *bd, const duong_t *duong_day);
/* Lệch ngang có dấu của (x, y) so với đường dạy, tìm quanh s_goi_y. *s_ra nhận s. */
float kh_lech(const ban_do_kh_t *bd, float x, float y, float s_goi_y, float *s_ra);
/* Một số đo ToF (mm; >= 2000 = không thấy gì) của cảm biến `cam_bien` khi xe ở vi_tri,
 * s_xe = quãng của xe trên đường dạy. */
/* ghi_cham = false: chỉ xoá ô trống dọc tia, không ghi điểm chạm (vật Lượt 1 cũng thấy ở đây). */
void kh_nap_tof(ban_do_kh_t *bd, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float s_xe,
                bool moi);
/* Đánh dấu vật tại điểm (x, y) trên sân (test, hoặc vật đã biết). */
void kh_dat_vat(ban_do_kh_t *bd, float x, float y, float s_goi_y);
/* Bản đồ Lượt 1 có sẵn (28/11): dựng lại vật Lượt 1 từ số đo ToF đã lưu cùng đường dạy (anh, n
 * điểm, mỗi điểm 2 cm), ghi lên bản đồ là vật cũ và đánh dấu vùng "vật cũ" để phân loại. */
void kh_nap_lan1(ban_do_kh_t *bd, const anh_lai_mau_t *anh, uint16_t n);
/* Số đo ToF này của vật mới không (điểm chạm không có vật Lượt 1 nào quanh đó). Chưa có bản đồ
 * Lượt 1 thì trả true. */
bool kh_vat_moi(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float s_xe);
/* Điểm chạm ToF này nằm trên lối thân xe Lượt 1 (lệch vệt dưới KH_LAN_THAN_CM, phía trước xe trong
 * KH_LAN_THAN_XA_CM) không: vật đó phải né dù cũ hay mới. */
bool kh_tren_lan_than(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float s_xe);
/* Đang ở gần vật (ToF trước / chéo đọc gần): chạy chậm KH_V_GAN_CMS. */
bool kh_dang_gan_vat(const uint16_t tof_mm[4]);
/* Đường dạy từ s_tu, dài dai_cm, rộng bằng thân xe, không có vật MỚI nào trên bản đồ. */
bool kh_duong_day_trong(const ban_do_kh_t *bd, float s_tu, float dai_cm);
/* Một dòng bản đồ (2 hàng ô = 4 cm từ s) để ghi log, trái xe bên trái: '#' vật cũ, 'x' vật mới,
 * 'c' ô cấm, '|' vệt Lượt 1 (trống), '.' trống. out cần KH_SO_COT + 1 ký tự. */
void kh_dong_ban_do(const ban_do_kh_t *bd, float s, char *out);
/* Xoá mọi ô cấm (dấu ảo), trả số ô đã xoá. */
unsigned kh_xoa_cam(ban_do_kh_t *bd);
/* Tìm đường từ xe (vi_tri, s_xe) tới cuối đường dạy. false: không có đường qua. */
bool kh_tim(ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, ket_qua_kh_t *ra);
/* Lách khe khi bản đồ bế tắc: tof_mm 4 số đo, e_huong = góc cần quay tới hướng đường dạy.
 * true: ra lệnh v, w bò qua; false: có vật ngay trước mũi. */
bool kh_lach_khe(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe,
                 const uint16_t tof_mm[4], float e_huong, float lech_cm, float *v, float *w);
/* Khe không lọt: cấm vùng ngay trước mũi xe để lần tìm sau chọn lối khác. false: đã cấm đủ. */
bool kh_cam_truoc(ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe);
/* ---- Thoát khi bị bịt (kiểu Bug2): lùi theo vệt vừa đi, rồi men theo mép vật cản tới khi
 * gặp lại đường dạy ở chỗ gần đích hơn; một phía không thoát thì quay lại thử phía kia. */
#define KH_VET_N 64              /* vệt: 64 điểm cách 2 cm = 128 cm gần nhất */
typedef enum {
    THOAT_KHONG = 0,
    THOAT_LUI_VET,               /* lùi theo đúng vệt vừa đi (chỗ đó chắc chắn trống) */
    THOAT_MEN,                   /* men theo mép vật cản bằng ToF chéo */
    THOAT_QUAY,                  /* quay đầu để men phía bên kia */
    THOAT_XONG,                  /* đã gặp lại đường dạy, chỗ gần đích hơn chỗ bị chặn */
    THOAT_HET,                   /* thử cả hai phía không thoát: dừng hẳn */
} pha_thoat_t;
typedef struct {
    pha_thoat_t pha;
    int tuong;                   /* phía có vật khi men: +1 bên trái, -1 bên phải */
    int so_phia;                 /* đã thử bao nhiêu phía */
    float s_cham;                /* quãng đường dạy chỗ bị chặn */
    float t;                     /* thời gian trong pha, s */
    float da_lui;                /* đã lùi theo vệt bao xa, cm */
    float th_quay;               /* hướng cần quay tới khi đổi phía */
    float vx[KH_VET_N], vy[KH_VET_N];
    int vet_n, vet_cuoi;         /* số điểm vệt, chỉ số điểm mới nhất */
    int vet_lui;                 /* đang lùi về điểm vệt này */
} thoat_t;
void kh_thoat_dat_lai(thoat_t *t);
/* Ghi vệt khi xe đang tiến (bên gọi gọi mỗi bước, tự bỏ qua nếu chưa đi đủ 2 cm). */
void kh_vet_ghi(thoat_t *t, float x, float y);
void kh_thoat_bat_dau(thoat_t *t, float s_xe, const uint16_t tof_mm[4]);
/* Một bước thoát: ra lệnh v, w. Trả pha sau bước (đổi pha thì bên gọi ghi log). */
pha_thoat_t kh_thoat_buoc(thoat_t *t, const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, float d_xe,
                          const uint16_t tof_mm[4], float dt, float *v, float *w);

/* Có vật MỚI (hoặc ô cấm) trên bản đồ trong xa_cm phía trước xe, trong hành lang thân xe không. */
bool kh_moi_chan_truoc(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, float xa_cm);
/* Lùi chậm có an toàn không (bản đồ không có vật ngay sau đuôi). */
bool kh_lui_duoc(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe);

#endif

#endif /* XE_H */
