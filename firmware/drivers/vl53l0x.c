/* Initialisation sequence follows ST's VL53L0X API (as distilled in the
 * widely used Pololu Arduino library): data init, static init with the
 * reference SPAD map and default tuning block, then reference calibration.
 */
#include "vl53l0x.h"

#include "bsp.h"
#include "robot_config.h"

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

#define IO_TIMEOUT_MS 200U

static bool s_ok;   /* sticky I2C status for the current init sequence */

static void wr8(const vl53l0x_t *d, uint8_t reg, uint8_t v) { s_ok = bsp_i2c_write(d->addr, reg, &v, 1) && s_ok; }

static void wr16(const vl53l0x_t *d, uint8_t reg, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
    s_ok = bsp_i2c_write(d->addr, reg, b, 2) && s_ok;
}

static uint8_t rd8(const vl53l0x_t *d, uint8_t reg)
{
    uint8_t v = 0;
    s_ok = bsp_i2c_read(d->addr, reg, &v, 1) && s_ok;
    return v;
}

static uint16_t rd16(const vl53l0x_t *d, uint8_t reg)
{
    uint8_t b[2] = { 0, 0 };
    s_ok = bsp_i2c_read(d->addr, reg, b, 2) && s_ok;
    return (uint16_t)((b[0] << 8) | b[1]);
}

/* ---- timing helpers ------------------------------------------------------ */
static uint32_t macro_period_ns(uint8_t vcsel_pclks)
{
    if (vcsel_pclks == 0U) {
        return 1U;
    }
    /* 2304 * pclks * 1655 can exceed 32 bits for a corrupted register value. */
    uint64_t ns = (uint64_t)2304U * (uint64_t)vcsel_pclks * 1655U;
    ns = (ns + 500U) / 1000U;
    return (ns > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)ns;
}

static uint32_t mclks_to_us(uint16_t mclks, uint8_t vcsel_pclks)
{
    uint32_t mp = macro_period_ns(vcsel_pclks);
    if (mp == 0U) {
        return 0U;
    }
    uint64_t us = ((uint64_t)mclks * (uint64_t)mp + mp / 2U) / 1000U;
    return (us > 0xFFFFFFFFULL) ? 0xFFFFFFFFU : (uint32_t)us;
}

static uint32_t us_to_mclks(uint32_t us, uint8_t vcsel_pclks)
{
    uint32_t mp = macro_period_ns(vcsel_pclks);
    return (us * 1000U + mp / 2U) / mp;
}

static uint16_t decode_timeout(uint16_t reg) { return (uint16_t)(((reg & 0x00FFU) << ((reg & 0xFF00U) >> 8)) + 1U); }

static uint16_t encode_timeout(uint32_t mclks)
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
} seq_t;

static void read_sequence(const vl53l0x_t *d, seq_t *s)
{
    uint8_t cfg = rd8(d, SYSTEM_SEQUENCE_CONFIG);

    s->tcc = (cfg >> 4) & 1U;
    s->dss = (cfg >> 3) & 1U;
    s->msrc = (cfg >> 2) & 1U;
    s->pre_range = (cfg >> 6) & 1U;
    s->final_range = (cfg >> 7) & 1U;

    s->pre_pclks = (uint8_t)((rd8(d, PRE_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    s->msrc_us = mclks_to_us((uint16_t)(rd8(d, MSRC_CONFIG_TIMEOUT_MACROP) + 1U), s->pre_pclks);
    s->pre_mclks = decode_timeout(rd16(d, PRE_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    s->pre_us = mclks_to_us(s->pre_mclks, s->pre_pclks);

    s->final_pclks = (uint8_t)((rd8(d, FINAL_RANGE_CONFIG_VCSEL_PERIOD) + 1U) << 1);
    uint16_t final_mclks = decode_timeout(rd16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI));
    if (s->pre_range) {
        final_mclks = (uint16_t)(final_mclks - s->pre_mclks);
    }
    s->final_us = mclks_to_us(final_mclks, s->final_pclks);
}

/* Time spent in every enabled step except the final range itself. */
static uint32_t sequence_overhead_us(const seq_t *s, uint32_t start_overhead)
{
    uint32_t us = start_overhead + 960U;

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

static uint32_t get_timing_budget(const vl53l0x_t *d)
{
    seq_t s;
    read_sequence(d, &s);
    return sequence_overhead_us(&s, 1910U) + (s.final_range ? s.final_us : 0U);
}

static bool set_timing_budget(const vl53l0x_t *d, uint32_t budget_us)
{
    seq_t s;

    if (budget_us < 20000U) {
        return false;
    }
    read_sequence(d, &s);
    uint32_t used = sequence_overhead_us(&s, 1320U);
    if (!s.final_range || used > budget_us) {
        return false;
    }
    uint32_t final_mclks = us_to_mclks(budget_us - used, s.final_pclks);
    if (s.pre_range) {
        final_mclks += s.pre_mclks;
    }
    wr16(d, FINAL_RANGE_CONFIG_TIMEOUT_MACROP_HI, encode_timeout(final_mclks));
    return true;
}

/* ---- init steps ---------------------------------------------------------- */
static bool get_spad_info(const vl53l0x_t *d, uint8_t *count, bool *is_aperture)
{
    wr8(d, 0x80, 0x01);
    wr8(d, 0xFF, 0x01);
    wr8(d, 0x00, 0x00);
    wr8(d, 0xFF, 0x06);
    wr8(d, 0x83, rd8(d, 0x83) | 0x04U);
    wr8(d, 0xFF, 0x07);
    wr8(d, 0x81, 0x01);
    wr8(d, 0x80, 0x01);
    wr8(d, 0x94, 0x6B);
    wr8(d, 0x83, 0x00);

    uint32_t t0 = bsp_millis();
    while (rd8(d, 0x83) == 0x00U) {
        if (!s_ok || bsp_millis() - t0 > IO_TIMEOUT_MS) {
            return false;
        }
    }
    wr8(d, 0x83, 0x01);
    uint8_t tmp = rd8(d, 0x92);
    *count = tmp & 0x7FU;
    *is_aperture = (tmp >> 7) & 1U;

    wr8(d, 0x81, 0x00);
    wr8(d, 0xFF, 0x06);
    wr8(d, 0x83, rd8(d, 0x83) & (uint8_t)~0x04U);
    wr8(d, 0xFF, 0x01);
    wr8(d, 0x00, 0x01);
    wr8(d, 0xFF, 0x00);
    wr8(d, 0x80, 0x00);
    return s_ok;
}

static bool ref_calibration(const vl53l0x_t *d, uint8_t vhv_init_byte)
{
    wr8(d, SYSRANGE_START, 0x01U | vhv_init_byte);
    uint32_t t0 = bsp_millis();
    while ((rd8(d, RESULT_INTERRUPT_STATUS) & 0x07U) == 0U) {
        if (!s_ok || bsp_millis() - t0 > IO_TIMEOUT_MS) {
            return false;
        }
    }
    wr8(d, SYSTEM_INTERRUPT_CLEAR, 0x01);
    wr8(d, SYSRANGE_START, 0x00);
    return s_ok;
}

/* ST default tuning settings (register, value). */
static const uint8_t k_tuning[][2] = {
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

bool vl53l0x_init(vl53l0x_t *dev, uint8_t new_addr, uint32_t timing_budget_us)
{
    uint8_t id = 0;

    dev->present = false;
    dev->addr = VL53L0X_DEFAULT_ADDR;
    s_ok = true;

    if (!bsp_i2c_read(dev->addr, IDENTIFICATION_MODEL_ID, &id, 1) || id != 0xEEU) {
        /* Nếu không phản hồi ở 0x29 (ví dụ sau soft reset chip vẫn giữ địa chỉ new_addr), thử new_addr */
        dev->addr = new_addr & 0x7FU;
        if (!bsp_i2c_read(dev->addr, IDENTIFICATION_MODEL_ID, &id, 1) || id != 0xEEU) {
            return false;
        }
    } else {
        wr8(dev, I2C_SLAVE_DEVICE_ADDRESS, new_addr & 0x7FU);
        if (!s_ok) {
            return false;
        }
        dev->addr = new_addr & 0x7FU;
    }

    /* Data init: 2V8 I/O, standard I2C mode, capture the stop variable. */
    wr8(dev, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV, rd8(dev, VHV_CONFIG_PAD_SCL_SDA_EXTSUP_HV) | 0x01U);
    wr8(dev, 0x88, 0x00);
    wr8(dev, 0x80, 0x01);
    wr8(dev, 0xFF, 0x01);
    wr8(dev, 0x00, 0x00);
    dev->stop_variable = rd8(dev, 0x91);
    wr8(dev, 0x00, 0x01);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, 0x80, 0x00);

    /* No signal-rate checks for MSRC / pre-range; return limit 0.25 MCPS. */
    wr8(dev, MSRC_CONFIG_CONTROL, rd8(dev, MSRC_CONFIG_CONTROL) | 0x12U);
    wr16(dev, FINAL_RANGE_CONFIG_MIN_COUNT_RATE_RTN_LIMIT, 32U);
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xFF);

    /* Static init: reference SPADs. */
    uint8_t spad_count = 0, map[6];
    bool aperture = false;
    if (!get_spad_info(dev, &spad_count, &aperture)) {
        return false;
    }
    s_ok = bsp_i2c_read(dev->addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6) && s_ok;
    wr8(dev, 0xFF, 0x01);
    wr8(dev, DYNAMIC_SPAD_REF_EN_START_OFFSET, 0x00);
    wr8(dev, DYNAMIC_SPAD_NUM_REQUESTED_REF_SPAD, 0x2C);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, GLOBAL_CONFIG_REF_EN_START_SELECT, 0xB4);

    uint8_t first = aperture ? 12U : 0U, enabled = 0;
    for (uint8_t i = 0; i < 48U; i++) {
        if (i < first || enabled == spad_count) {
            map[i / 8U] &= (uint8_t)~(1U << (i % 8U));
        } else if ((map[i / 8U] >> (i % 8U)) & 1U) {
            enabled++;
        }
    }
    s_ok = bsp_i2c_write(dev->addr, GLOBAL_CONFIG_SPAD_ENABLES_REF_0, map, 6) && s_ok;

    for (unsigned i = 0; i < sizeof k_tuning / sizeof k_tuning[0]; i++) {
        wr8(dev, k_tuning[i][0], k_tuning[i][1]);
    }

    /* Interrupt on new sample ready, active low (GPIO1 is not wired; the
     * status register is polled instead). */
    wr8(dev, SYSTEM_INTERRUPT_CONFIG_GPIO, 0x04);
    wr8(dev, GPIO_HV_MUX_ACTIVE_HIGH, rd8(dev, GPIO_HV_MUX_ACTIVE_HIGH) & (uint8_t)~0x10U);
    wr8(dev, SYSTEM_INTERRUPT_CLEAR, 0x01);

    uint32_t budget = get_timing_budget(dev);
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xE8);          /* disable MSRC and TCC */
    (void)set_timing_budget(dev, budget);

    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0x01);          /* VHV calibration */
    if (!ref_calibration(dev, 0x40)) {
        return false;
    }
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0x02);          /* phase calibration */
    if (!ref_calibration(dev, 0x00)) {
        return false;
    }
    wr8(dev, SYSTEM_SEQUENCE_CONFIG, 0xE8);

    if (timing_budget_us != 0U) {
        (void)set_timing_budget(dev, timing_budget_us);
    }

    /* Back-to-back continuous ranging. */
    wr8(dev, 0x80, 0x01);
    wr8(dev, 0xFF, 0x01);
    wr8(dev, 0x00, 0x00);
    wr8(dev, 0x91, dev->stop_variable);
    wr8(dev, 0x00, 0x01);
    wr8(dev, 0xFF, 0x00);
    wr8(dev, 0x80, 0x00);
    wr8(dev, SYSRANGE_START, 0x02);

    dev->present = s_ok;
    return s_ok;
}

bool vl53l0x_poll(vl53l0x_t *dev, uint16_t *range_mm)
{
    uint8_t status, b[12];

    if (!dev->present) {
        return false;
    }
    /* Most polls find no sample yet: probe the 1-byte status first
     * (~4 bus bytes) and only then burst the result block (~16 bytes). */
    if (!bsp_i2c_read(dev->addr, RESULT_INTERRUPT_STATUS, &status, 1)) {
        return false;
    }
    if ((status & 0x07U) == 0U) {
        return false; /* sample not ready yet */
    }
    /* 12 bytes from RESULT_RANGE_STATUS (0x14):
     * b[0]: range status (bits 6:3 = status code, 11 = STATUS_GOOD)
     * b[6..7]: peak signal rate, 9.7 fixed point (signal >= 13 is ~0.1 Mcps)
     * b[10..11]: range in mm (big endian)
     */
    if (!bsp_i2c_read(dev->addr, RESULT_RANGE_STATUS, b, sizeof b)) {
        return false;
    }

    uint8_t clear = 0x01U;
    (void)bsp_i2c_write(dev->addr, SYSTEM_INTERRUPT_CLEAR, &clear, 1);

    uint8_t range_status = (b[0] & 0x78U) >> 3;
    uint16_t signal = (uint16_t)((b[6] << 8) | b[7]);
    uint16_t mm = (uint16_t)((b[10] << 8) | b[11]);

    /* STATUS_GOOD is 11. Low signal rate (< 0.1 Mcps) indicates weak reflection/noise */
    if (range_status != 11U || signal < 13U || mm == 0U || mm >= TOF_MAX_VALID_MM) {
        *range_mm = VL53L0X_OUT_OF_RANGE;
    } else {
        *range_mm = mm;
    }
    return true;
}
