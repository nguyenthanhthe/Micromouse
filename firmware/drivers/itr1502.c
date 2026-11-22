#include "itr1502.h"

#include "bsp.h"
#include "robot_config.h"

static volatile uint16_t s_threshold = LINE_DEFAULT_THRESHOLD;
static uint32_t s_sum[2], s_count;

static void apply_window(void)
{
#if LINE_TAPE_IS_LOW
    bsp_adc_watchdog_window(s_threshold, 0x0FFFU);   /* trips below the threshold */
#else
    bsp_adc_watchdog_window(0U, s_threshold);        /* trips above the threshold */
#endif
}

void itr1502_init(void)
{
    bsp_line_led_enable(true);
    s_threshold = LINE_DEFAULT_THRESHOLD;
    apply_window();
    itr1502_calibration_reset();
}

uint16_t itr1502_raw(line_side_t side)
{
    if (side == LINE_LEFT) {
        return LINE_LEFT_ENABLE ? bsp_adc_line_left() : 0U;
    }
    return LINE_RIGHT_ENABLE ? bsp_adc_line_right() : 0U;
}

bool itr1502_on_tape(line_side_t side)
{
    if ((side == LINE_LEFT && !LINE_LEFT_ENABLE) || (side == LINE_RIGHT && !LINE_RIGHT_ENABLE)) {
        return false;
    }
#if LINE_TAPE_IS_LOW
    return itr1502_raw(side) < s_threshold;
#else
    return itr1502_raw(side) > s_threshold;
#endif
}

uint16_t itr1502_threshold(void) { return s_threshold; }

void itr1502_set_threshold(uint16_t thr)
{
    if (thr < 100U) {
        thr = 100U;
    } else if (thr > 4000U) {
        thr = 4000U;
    }
    uint32_t pm = bsp_irq_save();
    s_threshold = thr;
    apply_window();
    bsp_irq_restore(pm);
}

void itr1502_calibration_reset(void)
{
    s_sum[0] = s_sum[1] = 0;
    s_count = 0;
}

void itr1502_calibration_feed(void)
{
    if (s_count < 60000U) {
        s_sum[0] += bsp_adc_line_left();
        s_sum[1] += bsp_adc_line_right();
        s_count++;
    }
}

bool itr1502_calibration_commit(void)
{
    if (s_count < 50U) {
        return false;
    }
    uint32_t l = s_sum[0] / s_count, r = s_sum[1] / s_count;
#if LINE_TAPE_IS_LOW
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    uint32_t floor = l;
    (void)r;
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    uint32_t floor = r;
    (void)l;
#else
    uint32_t floor = l < r ? l : r;              /* the darker of the two */
#endif
    if (floor < 1500U) {
        return false;                            /* not a bright floor: wrong polarity or on tape */
    }
    /* Argon: 40% of bright floor prevents false trips on tile grout lines (2mm)
     * while decisively catching 19mm black tape (which drops below 20%). */
    s_threshold = (uint16_t)(floor * 4U / 10U);
#else
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    uint32_t floor = l;
    (void)r;
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    uint32_t floor = r;
    (void)l;
#else
    uint32_t floor = l > r ? l : r;
#endif
    if (floor > 2500U) {
        return false;
    }
    s_threshold = (uint16_t)(floor + (4095U - floor) / 2U);
#endif
    apply_window();
    return true;
}

void itr1502_irq_arm(bool on) { bsp_adc_watchdog_irq(on); }

/* ---- contrast capture (on-site calibration) ------------------------------ */
#define CAP_MIN_SAMPLES   50U
#define CAP_MIN_CONTRAST  300U   /* ADC counts a single sensor must span */
#define CAP_MIN_WINDOW    100U   /* usable room between tape and floor */

static uint16_t s_cap_min[2], s_cap_max[2];
static uint32_t s_cap_count;

void itr1502_capture_reset(void)
{
    s_cap_min[0] = s_cap_min[1] = 0xFFFFU;
    s_cap_max[0] = s_cap_max[1] = 0U;
    s_cap_count = 0;
}

void itr1502_capture_feed(void)
{
    uint16_t l = bsp_adc_line_left();
    uint16_t r = bsp_adc_line_right();

    if (l < s_cap_min[0]) {
        s_cap_min[0] = l;
    }
    if (l > s_cap_max[0]) {
        s_cap_max[0] = l;
    }
    if (r < s_cap_min[1]) {
        s_cap_min[1] = r;
    }
    if (r > s_cap_max[1]) {
        s_cap_max[1] = r;
    }
    s_cap_count++;
}

bool itr1502_capture_commit(void)
{
    uint32_t span_l, span_r;

    if (s_cap_count < CAP_MIN_SAMPLES) {
        return false;
    }
    /* Enabled sensor(s) have to have seen the tape and the floor. */
    span_l = (uint32_t)s_cap_max[0] - (uint32_t)s_cap_min[0];
    span_r = (uint32_t)s_cap_max[1] - (uint32_t)s_cap_min[1];
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    (void)span_r;
    if (span_l < CAP_MIN_CONTRAST) {
        return false;
    }
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    (void)span_l;
    if (span_r < CAP_MIN_CONTRAST) {
        return false;
    }
#else
    if (span_l < CAP_MIN_CONTRAST || span_r < CAP_MIN_CONTRAST) {
        return false;
    }
#endif
#if LINE_TAPE_IS_LOW
    /* White floor reads high, black tape reads low. The threshold has to sit
     * above the highest tape reading (so the tape always reads "tape") and
     * below the lowest floor reading (so the floor never does). Take the
     * conservative end of enabled spans and put the threshold 40% up the gap,
     * the same margin the floor calibration uses against tile grout. */
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    uint32_t tape = s_cap_min[0];
    uint32_t floor = s_cap_max[0];
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    uint32_t tape = s_cap_min[1];
    uint32_t floor = s_cap_max[1];
#else
    uint32_t tape = s_cap_min[0] > s_cap_min[1] ? s_cap_min[0] : s_cap_min[1];
    uint32_t floor = s_cap_max[0] < s_cap_max[1] ? s_cap_max[0] : s_cap_max[1];
#endif

    if (floor <= tape + CAP_MIN_WINDOW) {
        return false;
    }
    s_threshold = (uint16_t)(tape + (floor - tape) * 2U / 5U);
#else
    /* Mirrored polarity: black tape reads high, the floor reads low. */
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    uint32_t tape = s_cap_max[0];
    uint32_t floor = s_cap_min[0];
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    uint32_t tape = s_cap_max[1];
    uint32_t floor = s_cap_min[1];
#else
    uint32_t tape = s_cap_max[0] < s_cap_max[1] ? s_cap_max[0] : s_cap_max[1];
    uint32_t floor = s_cap_min[0] > s_cap_min[1] ? s_cap_min[0] : s_cap_min[1];
#endif

    if (tape <= floor + CAP_MIN_WINDOW) {
        return false;
    }
    s_threshold = (uint16_t)(floor + (tape - floor) * 3U / 5U);
#endif
    apply_window();
    return true;
}
