/******************************************************************************
 * cam_bien.c - CẢM BIẾN: 4 ToF, IMU, 2 mắt dò vạch, đo pin
 * Driver từng cảm biến + phần đọc chúng luân phiên ở vòng lặp chính (không đọc trong ngắt).
 * Gộp từ các file gốc: drivers/vl53l0x.c, drivers/mpu6050.c, drivers/itr1502.c, app/sensor_hub.c
 ******************************************************************************/

#include <math.h>

#include "xe.h"

/* ===================================================================== */
/* Cảm biến laser ToF VL53L0X  (file gốc: drivers/vl53l0x.c) */
/* ===================================================================== */

/* Trình tự khởi động theo API VL53L0X của ST (bản rút gọn trong thư viện Arduino
 * Pololu rất phổ biến): khởi tạo dữ liệu, khởi tạo tĩnh với bản đồ SPAD tham chiếu và
 * khối chỉnh mặc định, rồi hiệu chuẩn tham chiếu. */
#define SYSRANGE_START                              0x00U
#define SYSTEM_SEQUENCE_CONFIG                      0x01U
#define SYSTEM_INTERRUPT_CONFIG_GPIO                0x0AU
#define SYSTEM_INTERRUPT_CLEAR                      0x0BU
#define RESULT_INTERRUPT_STATUS                     0x13U
#define RESULT_RANGE_STATUS                         0x14U
#define FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT 0x44U
#define MSRC_CONFIG_TIMEOUT_MACROP                  0x46U
#define DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD         0x4EU
#define DYNAMIC_SPAD_REF_EN_START_OFFSET            0x4FU
#define PRE_RANGE_CONFIG_VCSEL_PERIOD               0x50U
#define PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI          0x51U
#define MSRC_CONFIG_CONTROL                         0x60U
#define FINAL_RANGE_CONFIG_VCSEL_PERIOD             0x70U
#define FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI        0x71U
#define GPIO_HV_MUX_ACTIVE_HIGH                     0x84U
#define VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV            0x89U
#define I2C_SLAVE_DEVICE_ADDRESS                    0x8AU
#define GLOBAL_CONFIG_SPAD_ENABLES_REF_0            0xB0U
#define GLOBAL_CONFIG_REF_EN_START_SELECT           0xB6U
#define IDENTIFICATION_MODEL_ID                     0xC0U

#define IO_HET_GIO_MS 200U

static bool s_ok;   /* trạng thái I2C "dính" của lần khởi động hiện tại (lỗi một lần là nhớ) */

static void ghi8(const cam_bien_tof_t *d, uint8_t thanh_ghi, uint8_t v) { s_ok = chip_i2c_ghi(d->dia_chi, thanh_ghi, &v, 1) && s_ok; }

static void ghi16(const cam_bien_tof_t *d, uint8_t thanh_ghi, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
    s_ok = chip_i2c_ghi(d->dia_chi, thanh_ghi, b, 2) && s_ok;
}

static uint8_t doc8(const cam_bien_tof_t *d, uint8_t thanh_ghi)
{
    uint8_t v = 0;
    s_ok = chip_i2c_doc(d->dia_chi, thanh_ghi, &v, 1) && s_ok;
    return v;
}

static uint16_t doc16(const cam_bien_tof_t *d, uint8_t thanh_ghi)
{
    uint8_t b[2] = { 0, 0 };
    s_ok = chip_i2c_doc(d->dia_chi, thanh_ghi, b, 2) && s_ok;
    return (uint16_t)((b[0] << 8) | b[1]);
}

/* ---- hàm phụ tính thời gian ------------------------------------------------ */
static uint32_t chu_ky_macro_ns(uint8_t vcsel_pclks)
{
    if (vcsel_pclks == 0U) {
        return 1U;
    }
    /* 2304 * pclks * 1655 có thể vượt 32 bit nếu thanh ghi đọc ra giá trị hỏng. */
    uint64_t ns = (uint64_t)2304U * (uint64_t)vcsel_pclks * 1655U;
    ns = (ns + 500U) / 1000U;
    return (ns > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)ns;
}

static uint32_t mclks_sang_us(uint16_t mclks, uint8_t vcsel_pclks)
{
    uint32_t mp = chu_ky_macro_ns(vcsel_pclks);
    if (mp == 0U) {
        return 0U;
    }
    uint64_t us = ((uint64_t)mclks * (uint64_t)mp + mp / 2U) / 1000U;
    return (us > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)us;
}

static uint32_t us_sang_mclks(uint32_t us, uint8_t vcsel_pclks)
{
    uint32_t mp = chu_ky_macro_ns(vcsel_pclks);
    return (us * 1000U + mp / 2U) / mp;
}

static uint16_t giai_ma_thoi_gian(uint16_t thanh_ghi) { return (uint16_t)(((thanh_ghi & 0x00FFU) << ((thanh_ghi & 0xFF00U) >> 8)) + 1U); }

static uint16_t ma_hoa_thoi_gian(uint32_t mclks)
{
    uint32_t ls;
    uint16_t ms = 0;

    if (mclks == 0U) {
        return 0;
    }
    ls = mclks - 1U;
    while ((ls & 0xFFFFFF00U) > 0U) {
        ls >>= 1;
        ms++;
    }
    return (uint16_t)((ms << 8) | (ls & 0xFFU));
}

typedef struct {
    bool tcc, msrc, dss, pre_range, final_range;
    uint8_t pre_pclks, final_pclks;
    uint16_t pre_mclks;
    uint32_t msrc_us, pre_us, final_us;
} trinh_tu_t;

static void doc_trinh_tu(const cam_bien_tof_t *d, trinh_tu_t *s)
{
    uint8_t cau_hinh_tt = doc8(d, SYSTEM_SEQUENCE_CONFIG);

    s->tcc = (cau_hinh_tt >> 4) & 1U;
    s->dss = (cau_hinh_tt >> 3) & 1U;
    s->msrc = (cau_hinh_tt >> 2) & 1U;
    s->pre_range = (cau_hinh_tt >> 6) & 1U;
    s->final_range = (cau_hinh_tt >> 7) & 1U;

    s->pre_pclks = (uint8_t)((doc8(d, PRE_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    s->msrc_us = mclks_sang_us((uint16_t)(doc8(d, MSRC_CONFIG_TIMEOUT_MACROP) + 1U), s->pre_pclks);
    s->pre_mclks = giai_ma_thoi_gian(doc16(d, PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    s->pre_us = mclks_sang_us(s->pre_mclks, s->pre_pclks);

    s->final_pclks = (uint8_t)((doc8(d, FINAL_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    uint16_t final_mclks = giai_ma_thoi_gian(doc16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    if (s->pre_range) {
        final_mclks = (uint16_t)(final_mclks - s->pre_mclks);
    }
    s->final_us = mclks_sang_us(final_mclks, s->final_pclks);
}

/* Thời gian của mọi bước đang bật, trừ chính bước đo cuối. */
static uint32_t trinh_tu_phu_us(const trinh_tu_t *s, uint32_t bat_dau_phu)
{
    uint32_t us = bat_dau_phu + 960U;

    if (s->tcc) {
        us += s->msrc_us + 590U;
    }
    if (s->dss) {
        us += 2U * (s->msrc_us + 690U);
    } else if (s->msrc) {
        us += s->msrc_us + 660U;
    }
    if (s->pre_range) {
        us += s->pre_us + 660U;
    }
    if (s->final_range) {
        us += 550U;
    }
    return us;
}

static uint32_t lay_ngan_sach_thoi_gian(const cam_bien_tof_t *d)
{
    trinh_tu_t s;
    doc_trinh_tu(d, &s);
    return trinh_tu_phu_us(&s, 1910U) + (s.final_range ? s.final_us : 0U);
}

static bool dat_ngan_sach_thoi_gian(const cam_bien_tof_t *d, uint32_t ngan_sach_us)
{
    trinh_tu_t s;

    if (ngan_sach_us < 20000U) {
        return false;
    }
    doc_trinh_tu(d, &s);
    uint32_t da_dung = trinh_tu_phu_us(&s, 1320U);
    if (!s.final_range || da_dung > ngan_sach_us) {
        return false;
    }
    uint32_t final_mclks = us_sang_mclks(ngan_sach_us - da_dung, s.final_pclks);
    if (s.pre_range) {
        final_mclks += s.pre_mclks;
    }
    ghi16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, ma_hoa_thoi_gian(final_mclks));
    return true;
}

/* ---- các bước khởi động --------------------------------------------------- */
static bool lay_thong_tin_spad(const cam_bien_tof_t *d, uint8_t *dem, bool *la_khau_do)
{
    ghi8(d, 0x80, 0x01);
    ghi8(d, 0xFF, 0x01);
    ghi8(d, 0x00, 0x00);
    ghi8(d, 0xFF, 0x06);
    ghi8(d, 0x83, doc8(d, 0x83) | 0x04U);
    ghi8(d, 0xFF, 0x07);
    ghi8(d, 0x81, 0x01);
    ghi8(d, 0x80, 0x01);
    ghi8(d, 0x94, 0x6B);
    ghi8(d, 0x83, 0x00);

    uint32_t t0 = chip_mili_giay();
    while (doc8(d, 0x83) == 0x00U) {
        if (!s_ok || chip_mili_giay() - t0 > IO_HET_GIO_MS) {
            return false;
        }
    }
    ghi8(d, 0x83, 0x01);
    uint8_t tam = doc8(d, 0x92);
    *dem = tam & 0x7FU;
    *la_khau_do = (tam >> 7) & 1U;

    ghi8(d, 0x81, 0x00);
    ghi8(d, 0xFF, 0x06);
    ghi8(d, 0x83, doc8(d, 0x83) & (uint8_t)~0x04U);
    ghi8(d, 0xFF, 0x01);
    ghi8(d, 0x00, 0x01);
    ghi8(d, 0xFF, 0x00);
    ghi8(d, 0x80, 0x00);
    return s_ok;
}

static bool hieu_chuan_tham_chieu(const cam_bien_tof_t *d, uint8_t vhv_byte_khoi_dong)
{
    ghi8(d, SYSRANGE_START, 0x01U | vhv_byte_khoi_dong);
    uint32_t t0 = chip_mili_giay();
    while ((doc8(d, RESULT_INTERRUPT_STATUS) & 0x07U) == 0U) {
        if (!s_ok || chip_mili_giay() - t0 > IO_HET_GIO_MS) {
            return false;
        }
    }
    ghi8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);
    ghi8(d, SYSRANGE_START, 0x00);
    return s_ok;
}

/* Bộ chỉnh mặc định của ST (thanh ghi, giá trị). */
static const uint8_t k_bang_chinh[][2] = {
    {0xFF, 0x01}, {0x00, 0x00}, {0xFF, 0x00}, {0x09, 0x00}, {0x10, 0x00}, {0x11, 0x00}, {0x24, 0x01}, {0x25, 0xFF},
    {0x75, 0x00}, {0xFF, 0x01}, {0x4E, 0x2C}, {0x48, 0x00}, {0x30, 0x20}, {0xFF, 0x00}, {0x30, 0x09}, {0x54, 0x00},
    {0x31, 0x04}, {0x32, 0x03}, {0x40, 0x83}, {0x46, 0x25}, {0x60, 0x00}, {0x27, 0x00}, {0x50, 0x06}, {0x51, 0x00},
    {0x52, 0x96}, {0x56, 0x08}, {0x57, 0x30}, {0x61, 0x00}, {0x62, 0x00}, {0x64, 0x00}, {0x65, 0x00}, {0x66, 0xA0},
    {0xFF, 0x01}, {0x22, 0x32}, {0x47, 0x14}, {0x49, 0xFF}, {0x4A, 0x00}, {0xFF, 0x00}, {0x7A, 0x0A}, {0x7B, 0x00},
    {0x78, 0x21}, {0xFF, 0x01}, {0x23, 0x34}, {0x42, 0x00}, {0x44, 0xFF}, {0x45, 0x26}, {0x46, 0x05}, {0x40, 0x40},
    {0x0E, 0x06}, {0x20, 0x1A}, {0x43, 0x40}, {0xFF, 0x00}, {0x34, 0x03}, {0x35, 0x44}, {0xFF, 0x01}, {0x31, 0x04},
    {0x4B, 0x09}, {0x4C, 0x05}, {0x4D, 0x04}, {0xFF, 0x00}, {0x44, 0x00}, {0x45, 0x20}, {0x47, 0x08}, {0x48, 0x28},
    {0x67, 0x00}, {0x70, 0x04}, {0x71, 0x01}, {0x72, 0xFE}, {0x76, 0x00}, {0x77, 0x00}, {0xFF, 0x01}, {0x0D, 0x01},
    {0xFF, 0x00}, {0x80, 0x01}, {0x01, 0xF8}, {0xFF, 0x01}, {0x8E, 0x01}, {0x00, 0x01}, {0xFF, 0x00}, {0x80, 0x00},
};

/* Khởi động 1 cảm biến ToF, đổi sang địa chỉ I2C riêng và cho đo liên tục. */
bool tof_khoi_dong(cam_bien_tof_t *thiet_bi, uint8_t dia_chi_moi, uint32_t ngan_sach_thoi_gian_us)
{
    uint8_t id = 0;

    thiet_bi->co_mat = false;
    thiet_bi->dia_chi = TOF_DIA_CHI_MAC_DINH;
    s_ok = true;

    if (!chip_i2c_doc(thiet_bi->dia_chi, IDENTIFICATION_MODEL_ID, &id, 1) || id != 0xEEU) {
        /* Nếu không phản hồi ở 0x29 (ví dụ sau soft reset chip vẫn giữ địa chỉ dia_chi_moi), thử dia_chi_moi */
        thiet_bi->dia_chi = dia_chi_moi & 0x7FU;
        if (!chip_i2c_doc(thiet_bi->dia_chi, IDENTIFICATION_MODEL_ID, &id, 1) || id != 0xEEU) {
            return false;
        }
    } else {
        ghi8(thiet_bi, I2C_SLAVE_DEVICE_ADDRESS, dia_chi_moi & 0x7FU);
        if (!s_ok) {
            return false;
        }
        thiet_bi->dia_chi = dia_chi_moi & 0x7FU;
    }

    /* Khởi tạo dữ liệu: chân I/O 2,8 V, I2C chế độ chuẩn, lưu lại stop variable. */
    ghi8(thiet_bi, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV, doc8(thiet_bi, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV) | 0x01U);
    ghi8(thiet_bi, 0x88, 0x00);
    ghi8(thiet_bi, 0x80, 0x01);
    ghi8(thiet_bi, 0xFF, 0x01);
    ghi8(thiet_bi, 0x00, 0x00);
    thiet_bi->bien_dung = doc8(thiet_bi, 0x91);
    ghi8(thiet_bi, 0x00, 0x01);
    ghi8(thiet_bi, 0xFF, 0x00);
    ghi8(thiet_bi, 0x80, 0x00);

    /* Không kiểm tra tốc độ tín hiệu cho MSRC / pre-range; giới hạn trả về 0,10 MCPS (khớp
     * ngưỡng tin_hieu >= 13 ở tof_doc() và tăng độ ổn định trên khối đen/nâu/bạc phản xạ kém). */
    ghi8(thiet_bi, MSRC_CONFIG_CONTROL, doc8(thiet_bi, MSRC_CONFIG_CONTROL) | 0x12U);
    ghi16(thiet_bi, FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, 13U);
    ghi8(thiet_bi, SYSTEM_SEQUENCE_CONFIG, 0xFF);

    /* Khởi tạo tĩnh: SPAD tham chiếu. */
    uint8_t so_spad = 0, ban_do[6];
    bool khau_do = false;
    if (!lay_thong_tin_spad(thiet_bi, &so_spad, &khau_do)) {
        return false;
    }
    s_ok = chip_i2c_doc(thiet_bi->dia_chi, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ban_do, 6) && s_ok;
    ghi8(thiet_bi, 0xFF, 0x01);
    ghi8(thiet_bi, DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    ghi8(thiet_bi, DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C);
    ghi8(thiet_bi, 0xFF, 0x00);
    ghi8(thiet_bi, GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);

    uint8_t dau_tien = khau_do ? 12U : 0U, da_bat = 0;
    for (uint8_t i = 0; i < 48U; i++) {
        if (i < dau_tien || da_bat == so_spad) {
            ban_do[i / 8U] &= (uint8_t)~(1U << (i % 8U));
        } else if ((ban_do[i / 8U] >> (i % 8U)) & 1U) {
            da_bat++;
        }
    }
    s_ok = chip_i2c_ghi(thiet_bi->dia_chi, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, ban_do, 6) && s_ok;

    for (unsigned i = 0; i < sizeof k_bang_chinh / sizeof k_bang_chinh[0]; i++) {
        ghi8(thiet_bi, k_bang_chinh[i][0], k_bang_chinh[i][1]);
    }

    /* Báo ngắt khi có mẫu mới, mức thấp (chân GPIO1 không nối dây; thay vào đó đọc thanh
     * ghi trạng thái). */
    ghi8(thiet_bi, SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    ghi8(thiet_bi, GPIO_HV_MUX_ACTIVE_HIGH, doc8(thiet_bi, GPIO_HV_MUX_ACTIVE_HIGH) & (uint8_t)~0x10U);
    ghi8(thiet_bi, SYSTEM_INTERRUPT_CLEAR, 0x01);

    uint32_t ngan_sach = lay_ngan_sach_thoi_gian(thiet_bi);
    ghi8(thiet_bi, SYSTEM_SEQUENCE_CONFIG, 0xE8);          /* tắt MSRC và TCC */
    (void)dat_ngan_sach_thoi_gian(thiet_bi, ngan_sach);

    ghi8(thiet_bi, SYSTEM_SEQUENCE_CONFIG, 0x01);          /* hiệu chuẩn VHV */
    if (!hieu_chuan_tham_chieu(thiet_bi, 0x40)) {
        return false;
    }
    ghi8(thiet_bi, SYSTEM_SEQUENCE_CONFIG, 0x02);          /* hiệu chuẩn pha */
    if (!hieu_chuan_tham_chieu(thiet_bi, 0x00)) {
        return false;
    }
    ghi8(thiet_bi, SYSTEM_SEQUENCE_CONFIG, 0xE8);

    if (ngan_sach_thoi_gian_us != 0U) {
        (void)dat_ngan_sach_thoi_gian(thiet_bi, ngan_sach_thoi_gian_us);
    }

    /* Đo liên tục, mẫu này nối tiếp mẫu kia. */
    ghi8(thiet_bi, 0x80, 0x01);
    ghi8(thiet_bi, 0xFF, 0x01);
    ghi8(thiet_bi, 0x00, 0x00);
    ghi8(thiet_bi, 0x91, thiet_bi->bien_dung);
    ghi8(thiet_bi, 0x00, 0x01);
    ghi8(thiet_bi, 0xFF, 0x00);
    ghi8(thiet_bi, 0x80, 0x00);
    ghi8(thiet_bi, SYSRANGE_START, 0x02);

    thiet_bi->co_mat = s_ok;
    return s_ok;
}

/* Hỏi cảm biến ToF đã có số đo mới chưa; có thì trả khoảng cách mm (0xFFFF = không thấy vật). */
bool tof_doc(cam_bien_tof_t *thiet_bi, uint16_t *khoang_cach_mm)
{
    uint8_t tinh_trang, b[12];

    if (!thiet_bi->co_mat) {
        return false;
    }
    /* Phần lớn các lần hỏi đều chưa có mẫu: đọc thử 1 byte trạng thái trước (~4 byte trên
     * bus), có mẫu rồi mới đọc cả khối kết quả (~16 byte). */
    if (!chip_i2c_doc(thiet_bi->dia_chi, RESULT_INTERRUPT_STATUS, &tinh_trang, 1)) {
        return false;
    }
    if ((tinh_trang & 0x07U) == 0U) {
        return false; /* chưa có mẫu */
    }
    /* 12 byte bắt đầu từ RESULT_RANGE_STATUS (0x14): b[0]: trạng thái đo (bit 6:3 = mã
     * trạng thái, 11 = STATUS_GOOD); b[6..7]: cường độ tín hiệu đỉnh, số thực dấu phẩy
     * tĩnh 9.7 (tín hiệu >= 13 tức ~0,1 Mcps); b[10..11]: khoảng cách theo mm (byte cao
     * trước). */
    if (!chip_i2c_doc(thiet_bi->dia_chi, RESULT_RANGE_STATUS, b, sizeof b)) {
        return false;
    }

    uint8_t thong = 0x01U;
    (void)chip_i2c_ghi(thiet_bi->dia_chi, SYSTEM_INTERRUPT_CLEAR, &thong, 1);

    uint8_t trang_thai_do = (b[0] & 0x78U) >> 3;
    uint16_t tin_hieu = (uint16_t)((b[6] << 8) | b[7]);
    uint16_t mm = (uint16_t)((b[10] << 8) | b[11]);

    /* STATUS_GOOD là 11. Tín hiệu yếu (< 0,1 Mcps) nghĩa là phản xạ kém hoặc nhiễu */
    if (trang_thai_do != 11U || tin_hieu < 13U || mm == 0U || mm >= TOF_HOP_LE_TOI_DA_MM) {
        *khoang_cach_mm = TOF_NGOAI_TAM;
    } else {
        *khoang_cach_mm = mm;
    }
    return true;
}

/* ===================================================================== */
/* Con quay / gia tốc MPU-6050  (file gốc: drivers/mpu6050.c) */
/* ===================================================================== */

#define IMU_DIA_CHI          0x68U
#define REG_SMPLRT_DIV    0x19U
#define REG_CONFIG        0x1AU
#define REG_GYRO_CONFIG   0x1BU
#define REG_ACCEL_CONFIG  0x1CU
#define REG_INT_PIN_CFG   0x37U
#define REG_INT_ENABLE    0x38U
#define REG_ACCEL_XOUT_H  0x3BU
#define REG_PWR_MGMT_1    0x6BU
#define REG_WHO_AM_I      0x75U

#define GYRO_LSB_MOI_DPS  65.5f      /* +-500 độ/s */
#define GIA_TOC_LSB_MOI_G   8192.0f    /* +-4 g */
#define DO_SANG_RAD        0.0174532925f

#define DO_LECH_CUA_SO       250        /* số mẫu: 0,5 s ở 500 Hz */
#define DO_LECH_DAO_DONG_TOI_DA   131        /* LSB thô: trong một cửa sổ, dao động đỉnh-đỉnh tối đa 2 độ/s */
#define DO_LECH_SO_CUA_SO_DU 4

static volatile int16_t s_z_tho_cuoi;
static volatile float s_do_lech_tho;             /* trung bình chạy của các cửa sổ được nhận */
static uint16_t s_so_cua_so;
static uint32_t s_do_lech_so_mau;               /* số mẫu đã đưa vào bộ ước lượng */
static int32_t s_cs_tong;
static int16_t s_cs_min, s_cs_max;
static uint16_t s_cs_n;

static bool wr(uint8_t thanh_ghi, uint8_t gia_tri_doc) { return chip_i2c_ghi(IMU_DIA_CHI, thanh_ghi, &gia_tri_doc, 1); }

/* Khởi động IMU MPU-6050: gyro ±500 °/s, gia tốc ±4 g, 500 mẫu/giây. */
bool imu_khoi_dong(void)
{
    uint8_t id = 0;

    if (!chip_i2c_doc(IMU_DIA_CHI, REG_WHO_AM_I, &id, 1)) {
        return false;
    }
    /* 0x68 là chip thật; hàng nhái trả về mã khác nhưng chạy giống nhau. */
    (void)id;
    if (!wr(REG_PWR_MGMT_1, 0x80U)) {       /* reset chip */
        return false;
    }
    chip_cho_ms(100);
    bool ok = wr(REG_PWR_MGMT_1, 0x01U);    /* đánh thức, lấy xung nhịp từ PLL gyro trục X */
    chip_cho_ms(10);
    ok = ok && wr(REG_CONFIG, 0x03U);       /* lọc thông thấp 42 Hz, tốc độ nội bộ 1 kHz */
    ok = ok && wr(REG_SMPLRT_DIV, 0x01U);   /* 500 Hz */
    ok = ok && wr(REG_GYRO_CONFIG, 0x08U);  /* +-500 độ/s */
    ok = ok && wr(REG_ACCEL_CONFIG, 0x08U); /* +-4 g */
    ok = ok && wr(REG_INT_PIN_CFG, 0x10U);  /* xung mức cao, đọc bất kỳ thanh ghi nào là xoá */
    ok = ok && wr(REG_INT_ENABLE, 0x01U);   /* có dữ liệu mới */
    imu_do_lech_hoc_lai();
    return ok;
}

/* Đọc 1 mẫu IMU: tốc độ quay và gia tốc 3 trục. */
bool imu_doc(mau_imu_t *ra)
{
    uint8_t b[14];

    if (!chip_i2c_doc(IMU_DIA_CHI, REG_ACCEL_XOUT_H, b, sizeof b)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        ra->gia_toc_g[i] = (float)(int16_t)((b[2 * i] << 8) | b[2 * i + 1]) / GIA_TOC_LSB_MOI_G;
    }
    s_z_tho_cuoi = (int16_t)((b[12] << 8) | b[13]);
    ra->gyro_z_rads = (float)IMU_GYRO_Z_DAU * ((float)s_z_tho_cuoi - s_do_lech_tho) / GYRO_LSB_MOI_DPS * DO_SANG_RAD;
    return true;
}

static void cua_so_bat_lai(void)
{
    s_cs_tong = 0;
    s_cs_n = 0;
    s_cs_min = INT16_MAX;
    s_cs_max = INT16_MIN;
}

/* Bắt đầu học lại độ lệch gyro (xe phải đứng yên). */
void imu_do_lech_hoc_lai(void)
{
    s_so_cua_so = 0;
    s_do_lech_so_mau = 0;
    cua_so_bat_lai();
}

/* Đưa 1 mẫu gyro vào bộ học độ lệch. */
void imu_do_lech_nap(void)
{
    s_do_lech_so_mau++;
    s_cs_tong += s_z_tho_cuoi;
    if (s_z_tho_cuoi < s_cs_min) {
        s_cs_min = s_z_tho_cuoi;
    }
    if (s_z_tho_cuoi > s_cs_max) {
        s_cs_max = s_z_tho_cuoi;
    }
    if (++s_cs_n < DO_LECH_CUA_SO) {
        return;
    }
    if ((int32_t)s_cs_max - (int32_t)s_cs_min <= DO_LECH_DAO_DONG_TOI_DA) {
        float trung_binh = (float)s_cs_tong / (float)DO_LECH_CUA_SO;
        /* Lúc đầu lấy trung bình thường, sau đó bám chậm (cửa sổ = 16). */
        uint16_t n = s_so_cua_so < 16U ? s_so_cua_so : 15U;
        s_do_lech_tho = (s_do_lech_tho * (float)n + trung_binh) / (float)(n + 1U);
        if (s_so_cua_so < UINT16_MAX) {
            s_so_cua_so++;
        }
    }
    cua_so_bat_lai();
}

/* Đã học xong độ lệch gyro chưa. */
bool imu_do_lech_san_sang(void) { return s_so_cua_so >= DO_LECH_SO_CUA_SO_DU; }
/* Độ lệch gyro đã học (°/s). */
float imu_do_lech_dps(void) { return s_do_lech_tho / GYRO_LSB_MOI_DPS; }
/* Số mẫu đã dùng để học độ lệch. */
uint16_t imu_do_lech_so_mau(void) { return (uint16_t)(s_do_lech_so_mau > 0xFFFFU ? 0xFFFFU : s_do_lech_so_mau); }

/* ===================================================================== */
/* Mắt dò vạch ITR1502 (chưa lắp trên xe)  (file gốc: drivers/itr1502.c) */
/* ===================================================================== */

static volatile uint16_t s_nguong = VACH_NGUONG_MAC_DINH;
static bool s_da_hieu_chuan;   /* ngưỡng đã học từ nền thật (không còn là số mặc định) */
static uint32_t s_tong[2], s_dem;

static void ap_cua_so(void)
{
#if VACH_BANG_DINH_LA_THAP
    chip_adc_canh_gac_nguong(s_nguong, 0x0FFFU);   /* báo khi xuống dưới ngưỡng */
#else
    chip_adc_canh_gac_nguong(0U, s_nguong);        /* báo khi lên trên ngưỡng */
#endif
}

/* Khởi tạo 2 mắt dò vạch với ngưỡng mặc định. */
void mat_vach_khoi_dong(void)
{
    chip_led_do_vach_bat(true);
    s_nguong = VACH_NGUONG_MAC_DINH;
    s_da_hieu_chuan = false;
    ap_cua_so();
    mat_vach_hieu_chuan_xoa();
}

/* Giá trị ADC thô của một mắt dò vạch. */
uint16_t mat_vach_tho(ben_vach_t ben)
{
    return ben == VACH_TRAI ? chip_adc_vach_trai() : chip_adc_vach_phai();
}

/* Mắt dò này đang ở trên vạch đen không (so với ngưỡng). */
bool mat_vach_tren_bang_dinh(ben_vach_t ben)
{
    if (!MAT_VACH_PHAI_DUNG_DUOC && ben == VACH_PHAI) {
        return false;                            /* mắt phải hỏng: không bao giờ tính là thấy vạch */
    }
#if VACH_BANG_DINH_LA_THAP
    return mat_vach_tho(ben) < s_nguong;
#else
    return mat_vach_tho(ben) > s_nguong;
#endif
}

/* Ngưỡng phân biệt sàn trắng / vạch đen đang dùng. */
uint16_t mat_vach_nguong(void) { return s_nguong; }

/* Ngưỡng đã học từ nền thật chưa. Chưa thì không được bật phanh theo vạch: ngưỡng
 * mặc định trên nền tối có thể biến cả sân thành "vạch" và xe phanh liên tục. */
bool mat_vach_da_hieu_chuan(void) { return s_da_hieu_chuan; }

/* Bắt đầu học độ sáng sàn trắng. */
void mat_vach_hieu_chuan_xoa(void)
{
    s_tong[0] = s_tong[1] = 0;
    s_dem = 0;
}

/* Đưa 1 mẫu sàn trắng vào bộ học. */
void mat_vach_hieu_chuan_nap(void)
{
    if (s_dem < 60000U) {
        s_tong[0] += chip_adc_vach_trai();
        s_tong[1] += chip_adc_vach_phai();
        s_dem++;
    }
}

/* Chốt ngưỡng từ các mẫu sàn đã học. */
bool mat_vach_hieu_chuan_chot(void)
{
    if (s_dem < 50U) {
        return false;
    }
    uint32_t l = s_tong[0] / s_dem;
    uint32_t r = MAT_VACH_PHAI_DUNG_DUOC ? s_tong[1] / s_dem : l;   /* mắt phải hỏng: chỉ dùng mắt trái */
#if VACH_BANG_DINH_LA_THAP
    uint32_t floor = l < r ? l : r;              /* lấy con tối hơn trong hai con */
    if (floor < 1500U) {
        return false;                            /* không phải nền sáng: sai chiều tín hiệu hoặc đang nằm trên vạch */
    }
    /* Đặt ngưỡng 40% của mức nền sáng: không báo nhầm ở các khe gạch (2 mm) mà vẫn bắt
     * chắc băng dính đen 19 mm (xuống dưới 20%). */
    s_nguong = (uint16_t)(floor * 4U / 10U);
#else
    uint32_t floor = l > r ? l : r;
    if (floor > 2500U) {
        return false;
    }
    s_nguong = (uint16_t)(floor + (4095U - floor) / 2U);
#endif
    ap_cua_so();
    s_da_hieu_chuan = true;
    return true;
}

/* Bật/tắt ngắt phanh khi chạm vạch. */
void mat_vach_bat_ngat(bool on) { chip_adc_canh_gac_ngat(on); }

/* ---- ghi tương phản (hiệu chuẩn tại sân) --------------------------------- */
#define GHI_SO_MAU_TOI_THIEU   50U
#define GHI_TUONG_PHAN_TOI_THIEU  300U   /* khoảng số đếm ADC mà mỗi mắt phải quét qua */
#define GHI_CUA_SO_TOI_THIEU    100U   /* khoảng hở dùng được giữa vạch và nền */

static uint16_t s_ghi_min[2], s_ghi_max[2];
static uint32_t s_ghi_dem;

/* Bắt đầu hiệu chuẩn tại chỗ (trượt xe qua trắng và đen). */
void mat_vach_ghi_xoa(void)
{
    s_ghi_min[0] = s_ghi_min[1] = 0xFFFFU;
    s_ghi_max[0] = s_ghi_max[1] = 0U;
    s_ghi_dem = 0;
}

/* Ghi nhận mẫu sáng nhất / tối nhất khi trượt xe. */
void mat_vach_ghi_nap(void)
{
    uint16_t l = chip_adc_vach_trai();
    uint16_t r = chip_adc_vach_phai();

    if (l < s_ghi_min[0]) {
        s_ghi_min[0] = l;
    }
    if (l > s_ghi_max[0]) {
        s_ghi_max[0] = l;
    }
    if (r < s_ghi_min[1]) {
        s_ghi_min[1] = r;
    }
    if (r > s_ghi_max[1]) {
        s_ghi_max[1] = r;
    }
    s_ghi_dem++;
}

/* Tính ngưỡng từ khoảng sáng-tối vừa trượt qua. */
bool mat_vach_ghi_chot(void)
{
    uint32_t khoang_trai, khoang_phai;

    if (s_ghi_dem < GHI_SO_MAU_TOI_THIEU) {
        return false;
    }
    if (!MAT_VACH_PHAI_DUNG_DUOC) {
        /* Mắt phải hỏng: coi như nó đọc y hệt mắt trái, các phép tính dưới chỉ còn mắt trái. */
        s_ghi_min[1] = s_ghi_min[0];
        s_ghi_max[1] = s_ghi_max[0];
    }
    /* Cả hai mắt đều phải đã thấy vạch và thấy nền. */
    khoang_trai = (uint32_t)s_ghi_max[0] - (uint32_t)s_ghi_min[0];
    khoang_phai = (uint32_t)s_ghi_max[1] - (uint32_t)s_ghi_min[1];
    if (khoang_trai < GHI_TUONG_PHAN_TOI_THIEU || khoang_phai < GHI_TUONG_PHAN_TOI_THIEU) {
        return false;
    }
#if VACH_BANG_DINH_LA_THAP
    /* Nền trắng đọc cao, băng dính đen đọc thấp. Ngưỡng phải nằm trên mức vạch cao nhất
     * (để vạch luôn là "vạch") và dưới mức nền thấp nhất (để nền không bao giờ là vạch).
     * Lấy đầu thận trọng của cả hai khoảng rồi đặt ngưỡng ở 40% khe hở, cùng biên độ an
     * toàn như khi hiệu chuẩn nền chống khe gạch. */
    uint32_t vach = s_ghi_min[0] > s_ghi_min[1] ? s_ghi_min[0] : s_ghi_min[1];
    uint32_t floor = s_ghi_max[0] < s_ghi_max[1] ? s_ghi_max[0] : s_ghi_max[1];

    if (floor <= vach + GHI_CUA_SO_TOI_THIEU) {
        return false;
    }
    s_nguong = (uint16_t)(vach + (floor - vach) * 2U / 5U);
#else
    /* Ngược chiều: băng dính đen đọc cao, nền đọc thấp. */
    uint32_t vach = s_ghi_max[0] < s_ghi_max[1] ? s_ghi_max[0] : s_ghi_max[1];
    uint32_t floor = s_ghi_min[0] > s_ghi_min[1] ? s_ghi_min[0] : s_ghi_min[1];

    if (vach <= floor + GHI_CUA_SO_TOI_THIEU) {
        return false;
    }
    s_nguong = (uint16_t)(floor + (vach - floor) * 3U / 5U);
#endif
    ap_cua_so();
    s_da_hieu_chuan = true;
    return true;
}

/* ===================================================================== */
/* Đọc luân phiên ToF, IMU, pin ở vòng lặp chính  (file gốc: app/sensor_hub.c) */
/* ===================================================================== */

#define TOF_DIA_CHI_GOC      0x30U
#define TOF_CU_MS       200U     /* lâu như vậy không có mẫu mới -> coi như "không thấy vật" */
/* Đo nối tiếp cho mỗi ngân sách thời gian một mẫu. Mỗi cảm biến chỉ được hỏi lại khi
 * sắp tới hạn mẫu kế tiếp, nên bus chỉ chở ~1-3 lần đọc trạng thái 1 byte mỗi mẫu thay
 * vì hỏi liên tục mỗi 4 ms. */
#define TOF_CHU_KY_US      TOF_NGAN_SACH_THOI_GIAN_US
#define TOF_SOM_US       2000U
#define TOF_I2C_NGHI_US 50000U   /* một cảm biến hỏng không được làm vong_lap_chinh đứng vì hết giờ I2C liên tiếp */
#define IMU_DU_PHONG_US    4000U    /* vẫn hỏi định kỳ nếu chân MPU_INT không bao giờ báo */
#define IMU_CU_US       100000U  /* 100 ms không có mẫu gyro -> chỉ dùng encoder */
#define IMU_DT_TOI_DA_S       0.02f
/* Cập nhật vận tốc bằng 0: hai bánh đứng yên đủ lâu và tốc độ quay còn lại dưới
 * DUNG_YEN_TOI_DA_RADS (2 độ/s) nghĩa là xe đang đỗ, không phải đang quay. */
#define DUNG_YEN_GIU_MS       300U
#define DUNG_YEN_TOI_DA_RADS      0.035f
#define PIN_CHU_KY_MS     20U

static cam_bien_tof_t s_tof[SO_TOF];
static uint16_t s_khoang_cach[SO_TOF];
static uint32_t s_khoang_cach_ms[SO_TOF];
static uint32_t s_tof_den_han_us[SO_TOF];
static uint32_t s_tof_so_mau;
static uint8_t s_tof_mat_na, s_tof_tiep;
static ham_mau_tof s_tof_goi_lai;

static bool s_imu_ok, s_dung_yen = true;
static volatile bool s_imu_ngat;
static volatile float s_gyro_z;               /* tốc độ quay mới nhất, cho lệnh $TEST,IMU */
static float s_gia_toc_g[3];                    /* mẫu mới nhất, để tính nghiêng/chúc/lắc */
static uint32_t s_imu_cuoi_us;
static uint32_t s_nghieng_tu_ms;
static bool s_bi_nghieng, s_bi_nhac;
static int32_t s_dung_yen_trai, s_dung_yen_phai;
static uint32_t s_dung_yen_ms;

static float s_pin = PIN_DANH_DINH_V;
static float s_pin_nhanh = PIN_DANH_DINH_V;
static bool s_pin_da_khoi_tao, s_da_thay_pin;
static uint32_t s_pin_ms;
static uint32_t s_tof_doc_us;

static float doc_pin_v(void)
{
    return (float)chip_adc_pin() * (3.3f / 4095.0f) * PIN_CAU_PHAN_AP + PIN_SUT_AP_DIODE_V;
}

/* Hàm được gọi khi IMU báo có mẫu mới (ngắt chân PC13). */
void chip_imu_ngat_goi_lai(void) { s_imu_ngat = true; }

static void tof_khoi_dong_ca_bon(void)
{
    for (uint8_t i = 0; i < SO_TOF; i++) {
        chip_xshut_ghi(i, false);
        s_khoang_cach[i] = TOF_NGOAI_TAM;
    }
    chip_cho_ms(30);   /* Giữ chân tắt 30 ms để chip xả hết trạng thái bên trong */
    s_tof_mat_na = 0;
    /* Bật từng con một: mỗi cảm biến khởi động ở địa chỉ 0x29 rồi được dời sang 0x30 + i. */
    for (uint8_t i = 0; i < SO_TOF; i++) {
        chip_xshut_ghi(i, true);
        chip_cho_ms(15);  /* Chờ bộ dao động và ROM bên trong cảm biến khởi động */
        bool ok = false;
        for (uint8_t thu_lai = 0; thu_lai < 3; thu_lai++) {
            if (tof_khoi_dong(&s_tof[i], (uint8_t)(TOF_DIA_CHI_GOC + i), TOF_NGAN_SACH_THOI_GIAN_US)) {
                ok = true;
                break;
            }
            chip_cho_ms(10);
        }
        if (ok) {
            s_tof_mat_na |= (uint8_t)(1U << i);
            s_tof_den_han_us[i] = chip_micro_giay();          /* hỏi ngay từ đầu */
        } else {
            chip_xshut_ghi(i, false);   /* giữ cảm biến hỏng tránh xa địa chỉ mặc định */
        }
    }
}

/* Khởi động 4 ToF (đổi địa chỉ lần lượt) và IMU. */
void cb_khoi_dong(void)
{
    tof_khoi_dong_ca_bon();
    s_imu_ok = imu_khoi_dong();
    odo_dung_gyro(s_imu_ok);
    s_imu_cuoi_us = chip_micro_giay();
    /* ponytail: lấy giá trị pin ngay từ ADC thật để trạng thái lúc bật và việc nhận biết
     * cắm USB có ngay lập tức */
    s_pin = s_pin_nhanh = doc_pin_v();
    s_pin_da_khoi_tao = true;
    s_da_thay_pin = s_pin > 5.0f;
    s_pin_ms = chip_mili_giay();
    dk_dat_dien_ap_pin(s_pin > 5.0f ? s_pin : PIN_DANH_DINH_V);
}

/* Đăng ký hàm sẽ được gọi mỗi khi có 1 số đo ToF mới. */
void cb_khi_co_mau_tof(ham_mau_tof fn) { s_tof_goi_lai = fn; }

/* Báo cho bộ học độ lệch biết xe đang đứng yên hay đang chạy. */
void cb_dat_dung_yen(bool dung_yen_tai_cho)
{
    if (dung_yen_tai_cho && !s_dung_yen) {
        imu_do_lech_hoc_lai();
        odo_dat_toc_do_gyro(0.0f);    /* đứng yên thì không cập nhật tốc độ quay: giá trị cũ sẽ làm hướng xe trôi */
    }
    s_dung_yen = dung_yen_tai_cho;
    s_bi_nhac = false;
    s_bi_nghieng = false;
}

/* Đúng khi cả hai encoder không nhúc nhích trong DUNG_YEN_GIU_MS và gyro không thấy
 * quay thật. Bánh nhích một xung hoặc có quay thật thì bắt đầu đếm lại. */
static bool dung_yen(float gyro_rads)
{
    int32_t l, r;
    uint32_t ms = chip_mili_giay();

    dk_lay_tong_encoder(&l, &r);
    if (l != s_dung_yen_trai || r != s_dung_yen_phai || fabsf(gyro_rads) > DUNG_YEN_TOI_DA_RADS) {
        s_dung_yen_trai = l;
        s_dung_yen_phai = r;
        s_dung_yen_ms = ms;
        return false;
    }
    return ms - s_dung_yen_ms >= DUNG_YEN_GIU_MS;
}

static void phuc_vu_imu(void)
{
    uint32_t bay_gio = chip_micro_giay();
    mau_imu_t m;

    if (!s_imu_ok || (!s_imu_ngat && bay_gio - s_imu_cuoi_us < IMU_DU_PHONG_US)) {
        return;
    }
    s_imu_ngat = false;
    if (!imu_doc(&m)) {
        if (bay_gio - s_imu_cuoi_us > IMU_CU_US) {
            odo_dung_gyro(false);
        }
        return;
    }
    odo_dung_gyro(true);
    s_gyro_z = m.gyro_z_rads;
    s_gia_toc_g[0] = m.gia_toc_g[0];
    s_gia_toc_g[1] = m.gia_toc_g[1];
    s_gia_toc_g[2] = m.gia_toc_g[2];
    float dt = (float)(bay_gio - s_imu_cuoi_us) * 1e-6f;
    s_imu_cuoi_us = bay_gio;

    if (s_dung_yen) {
        imu_do_lech_nap();
    } else if (dung_yen(m.gyro_z_rads)) {
        /* Đỗ trong chế độ LÁI TAY/CHẠY: giữ nguyên hướng và tiếp tục học độ lệch gyro khi nó
         * trôi theo nhiệt độ (phép kiểm tra độ dao động trong cửa sổ vẫn loại chuyển động). */
        imu_do_lech_nap();
        odo_dat_toc_do_gyro(0.0f);
    } else if (dt < IMU_DT_TOI_DA_S) {
        odo_dat_toc_do_gyro(m.gyro_z_rads * tham_so_xe()->gyro_he_so);
    }

#if defined(NHAC_XE_NGHIENG_G)
    if (NHAC_XE_NGHIENG_G > 0.0f) {
        bool bi_nghieng = fabsf(m.gia_toc_g[0]) > NHAC_XE_NGHIENG_G || fabsf(m.gia_toc_g[1]) > NHAC_XE_NGHIENG_G;
        uint32_t ms = chip_mili_giay();
        if (!bi_nghieng) {
            s_bi_nghieng = false;
        } else if (!s_bi_nghieng) {
            s_bi_nghieng = true;
            s_nghieng_tu_ms = ms;
        } else if (ms - s_nghieng_tu_ms >= NHAC_XE_NGHIENG_MS) {
            s_bi_nhac = true;
        }
    }
#endif
}

static void phuc_vu_tof(void)
{
    uint32_t bay_gio_us = chip_micro_giay();
    uint32_t bay_gio_ms = chip_mili_giay();
    uint16_t mm;

    if (bay_gio_us - s_tof_doc_us < 1000U) {      /* mỗi mili giây đọc tối đa một cảm biến */
        return;
    }
    s_tof_doc_us = bay_gio_us;

    /* Đọc xoay vòng các cảm biến đã (gần) tới hạn mẫu. */
    bool co_cap_nhat = false;
    for (uint8_t k = 0; k < SO_TOF; k++) {
        uint8_t i = (uint8_t)((s_tof_tiep + k) % SO_TOF);

        if (!(s_tof_mat_na & (1U << i)) || (int32_t)(bay_gio_us - s_tof_den_han_us[i]) < 0) {
            continue;
        }
        s_tof_tiep = (uint8_t)((i + 1U) % SO_TOF);
        /* Hàm đọc cũng trả false khi "chưa có mẫu": chỉ lỗi bus thật, thấy qua số lỗi I2C tăng
         * lên, mới được cho cảm biến nghỉ. */
        uint32_t so_loi_i2c = chip_i2c_so_loi();
        if (tof_doc(&s_tof[i], &mm)) {
            /* Lọc số rác < TOF_RAC_MM TRƯỚC khi cộng bù sai số (tránh bù âm biến vật sát thành 65535). */
            if (mm < TOF_RAC_MM) {
                mm = TOF_NGOAI_TAM;            /* số rác: coi như không thấy gì */
            }
            if (mm < TOF_DOI_NGANG_TOI_DA_MM) {
                /* 28/11: sai số riêng của từng ToF ($CAL,TOF; nhóm khác đo được ToF đọc ngắn ~3 cm). */
                const tham_so_t *ts = tham_so_xe();
                const float bu[4] = { ts->tof_bu0, ts->tof_bu1, ts->tof_bu2, ts->tof_bu3 };
                float da_bu = (float)mm + bu[i < 4U ? i : 0U];
                mm = (uint16_t)(da_bu > 1.0f ? da_bu + 0.5f : 1.0f);
            }
            if (mm < TOF_DOI_NGANG_TOI_DA_MM) {
                /* Gần: tia giữa chạm mặt khối (x cos 25 độ). Xa hơn TOF_GAN_TIA_GIUA_MM (ngang):
                 * tia giữa đã bay qua đỉnh khối 10 cm, chỉ mép dưới nón chạm (x cos 12,5 độ). */
                float ngang = (float)mm * TOF_HE_SO_NGANG;
                if (ngang > (float)TOF_GAN_TIA_GIUA_MM) {
                    ngang = (float)mm * TOF_HE_SO_NGANG_XA;
                }
                mm = (uint16_t)(ngang + 0.5f);
            }
            s_khoang_cach[i] = mm;
            s_khoang_cach_ms[i] = bay_gio_ms;
            s_tof_den_han_us[i] = bay_gio_us + TOF_CHU_KY_US - TOF_SOM_US;
            s_tof_so_mau++;
            co_cap_nhat = true;
            if (s_tof_goi_lai) {
                s_tof_goi_lai(i, mm);
            }
        } else {
            if (chip_i2c_so_loi() != so_loi_i2c) {
                s_tof_den_han_us[i] = bay_gio_us + TOF_I2C_NGHI_US;
            }
            if (bay_gio_ms - s_khoang_cach_ms[i] > TOF_CU_MS && s_khoang_cach[i] != TOF_NGOAI_TAM) {
                s_khoang_cach[i] = TOF_NGOAI_TAM;
                an_toan_tof_vat_la(i, false);  /* hết hạn mẫu: xoá cờ vật lạ cũ của cảm biến này */
                co_cap_nhat = true;
            }
        }
        break;
    }
    /* Chỉ cập nhật lớp an toàn khi thật sự có mẫu ToF mới (hoặc hết hạn), để TOF_DUNG_SO_MAU = 2
     * thật sự yêu cầu 2 mẫu cảm biến chứ không bị 1 mẫu nhiễu giữ trong mảng kích trong 2 ms. */
    if (co_cap_nhat) {
        an_toan_cap_nhat_tof(s_khoang_cach, SO_TOF);
    }
}

static void phuc_vu_pin(void)
{
    uint32_t bay_gio = chip_mili_giay();

    if (bay_gio - s_pin_ms < PIN_CHU_KY_MS) {
        return;
    }
    s_pin_ms = bay_gio;
    float v = doc_pin_v();
    if (!s_pin_da_khoi_tao) {
        s_pin = s_pin_nhanh = v;
        s_pin_da_khoi_tao = true;
    } else {
        /* Lọc EMA 95/5 làm mượt nhiễu PWM 20 kHz; EMA nhanh 35% (hằng số thời gian ~57 ms) bắt sụt áp */
        s_pin += 0.05f * (v - s_pin);
        s_pin_nhanh += 0.35f * (v - s_pin_nhanh);
    }
    if (s_pin > 5.0f) {
        s_da_thay_pin = true;
    }
    /* Chỉ cắm USB thì cầu phân áp đọc ~0 V: giữ hệ số vòng điều khiển ở mức hợp lý. */
    dk_dat_dien_ap_pin(s_pin > 5.0f ? s_pin : PIN_DANH_DINH_V);
}

/* Gọi liên tục ở vòng lặp chính: đọc ToF, IMU, đo pin (không bao giờ trong ngắt). */
void cb_doc_luan_phien(void)
{
    phuc_vu_imu();
    phuc_vu_tof();
    phuc_vu_pin();
}

/* IMU có hoạt động không. */
bool cb_imu_ok(void) { return s_imu_ok; }
/* Gyro đã học xong độ lệch, dùng được chưa. */
bool cb_gyro_san_sang(void) { return !s_imu_ok || imu_do_lech_san_sang(); }
/* Tốc độ quay quanh trục đứng (rad/s), đã trừ độ lệch. */
float cb_gyro_z(void) { return s_gyro_z; }
/* Cảm biến ToF nào đang hoạt động (mỗi bit = 1 cảm biến). */
uint8_t cb_tof_mat_na_co(void) { return s_tof_mat_na; }
/* Tổng số mẫu ToF đã đọc. */
uint32_t cb_tof_so_mau(void) { return s_tof_so_mau; }
/* Mảng 4 khoảng cách ToF mới nhất (mm). */
const uint16_t *cb_tof_khoang_cach(void) { return s_khoang_cach; }
/* Điện áp pin đã lọc (V). */
float cb_pin(void) { return s_pin; }
/* Điện áp pin lọc nhanh (bắt sụt áp đột ngột). */
float cb_pin_nhanh(void) { return s_pin_nhanh; }
/* Có pin cắm không (hay đang chạy bằng nguồn USB / ST-Link). */
bool cb_co_pin(void) { return s_da_thay_pin; }
/* Xe có đang bị nhấc lên / lật nghiêng không. */
bool cb_bi_nhac(void) { return s_bi_nhac; }

/* Độ nghiêng tính từ véc-tơ trọng lực: x tiến, y trái, z lên (hệ toạ độ xe). Dữ liệu
 * cũ hơn 100 ms hoặc mất IMU thì trả false và giữ góc cũ. */
bool cb_nghieng_do(float *goc_chuc_do, float *goc_lac_do)
{
    if (!s_imu_ok || chip_micro_giay() - s_imu_cuoi_us > IMU_CU_US) {
        return false;
    }
    float az = s_gia_toc_g[2];
    if (fabsf(az) < 0.05f) {
        az = (az >= 0.0f) ? 0.05f : -0.05f;    /* chặn miền của atan2 khi nghiêng từ 87 độ trở lên */
    }
    *goc_chuc_do = atan2f(s_gia_toc_g[0], fabsf(az)) * 57.29578f;
    *goc_lac_do = atan2f(s_gia_toc_g[1], fabsf(az)) * 57.29578f;
    return true;
}
