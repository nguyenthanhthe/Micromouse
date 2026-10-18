#include "tcrt5000.h"

#include "bsp.h"
#include "robot_config.h"

static uint16_t s_threshold = LINE_DEFAULT_THRESHOLD;
static uint32_t s_sum[2], s_count;

static void apply_window(void)
{
#if LINE_TAPE_IS_LOW
    bsp_adc_watchdog_window(s_threshold, 0x0FFFU);   /* trips below the threshold */
#else
    bsp_adc_watchdog_window(0U, s_threshold);        /* trips above the threshold */
#endif
}

void tcrt5000_init(void)
{
    bsp_line_led_enable(true);
    s_threshold = LINE_DEFAULT_THRESHOLD;
    apply_window();
    tcrt5000_calibration_reset();
}

uint16_t tcrt5000_raw(line_side_t side)
{
    return side == LINE_LEFT ? bsp_adc_line_left() : bsp_adc_line_right();
}

bool tcrt5000_on_tape(line_side_t side)
{
#if LINE_TAPE_IS_LOW
    return tcrt5000_raw(side) < s_threshold;
#else
    return tcrt5000_raw(side) > s_threshold;
#endif
}

uint16_t tcrt5000_threshold(void) { return s_threshold; }

void tcrt5000_calibration_reset(void)
{
    s_sum[0] = s_sum[1] = 0;
    s_count = 0;
}

void tcrt5000_calibration_feed(void)
{
    if (s_count < 60000U) {
        s_sum[0] += bsp_adc_line_left();
        s_sum[1] += bsp_adc_line_right();
        s_count++;
    }
}

bool tcrt5000_calibration_commit(void)
{
    if (s_count < 50U) {
        return false;
    }
    uint32_t l = s_sum[0] / s_count, r = s_sum[1] / s_count;
#if LINE_TAPE_IS_LOW
    uint32_t floor = l < r ? l : r;              /* the darker of the two */
    if (floor < 1500U) {
        return false;                            /* not a bright floor: wrong polarity or on tape */
    }
    s_threshold = (uint16_t)(floor / 2U);
#else
    uint32_t floor = l > r ? l : r;
    if (floor > 2500U) {
        return false;
    }
    s_threshold = (uint16_t)(floor + (4095U - floor) / 2U);
#endif
    apply_window();
    return true;
}

void tcrt5000_irq_arm(bool on) { bsp_adc_watchdog_irq(on); }
