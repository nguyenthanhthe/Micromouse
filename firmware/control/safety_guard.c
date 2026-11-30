#include "safety_guard.h"

#include "bsp.h"
#include "drv8833.h"
#include "itr1502.h"
#include "robot_config.h"

typedef enum {
    SG_CLEAR = 0,
    SG_LINE_PENDING,    /* ISR braked; waiting for the 1 kHz confirmation */
    SG_LINE_BRAKE,
    SG_LINE_BACKOFF,
    SG_LINE_PIVOT,
    SG_LINE_GAVE_UP,
    SG_TOF_HALT,
    SG_TOF_BACKOFF,
    SG_TOF_GAVE_UP,
} sg_state_t;

/* Ownership: s_state and the counters below are written only by the 1 kHz
 * tick (or by main-loop calls inside a critical section). The ADC ISR runs at
 * a higher priority and may preempt the tick mid-switch, so it never touches
 * s_state: it brakes and raises s_line_latch, which the tick consumes. */
static volatile sg_state_t s_state;
static volatile bool s_line_latch;
static volatile bool s_line_armed, s_tof_armed;
static volatile bool s_tof_blocked;
static uint16_t s_timer_ms, s_tof_clear_ms;
static uint8_t s_confirm, s_clear;
static bool s_hit_left, s_hit_right;
static uint8_t s_line_retries;
static uint8_t s_tof_streak, s_tof_retries;
static volatile uint16_t s_line_events, s_tof_events;

static const uint16_t k_halt_mm[TOF_COUNT] = TOF_HALT_MM;
static bool s_unknown_close[TOF_COUNT];
static uint16_t s_diag_halt_mm;         /* 0 = TOF_HALT_MM; diagonals are the first and last sensor */

static void enter(sg_state_t st)
{
    s_state = st;
    s_timer_ms = 0;
    s_tof_clear_ms = 0;
}

void safety_guard_init(void)
{
    s_line_armed = s_tof_armed = false;
    safety_guard_reset();
}

/* Main loop: masked so the tick never sees a half-reset guard. */
void safety_guard_reset(void)
{
    uint32_t pm = bsp_irq_save();
    s_state = SG_CLEAR;
    s_line_latch = false;
    s_timer_ms = 0;
    s_confirm = s_clear = 0;
    s_line_retries = 0;
    s_tof_blocked = false;
    s_tof_streak = s_tof_retries = 0;
    s_line_events = s_tof_events = 0;
    for (uint8_t i = 0; i < TOF_COUNT; i++) {
        s_unknown_close[i] = false;
    }
    bsp_irq_restore(pm);
}

/* Main loop: masked because arming read-modify-writes ADC1->CR1, which the
 * ADC ISR and the tick also write. */
void safety_guard_arm(bool line, bool tof)
{
    uint32_t pm = bsp_irq_save();
    s_tof_armed = tof;
    if (line != s_line_armed) {
        s_line_armed = line;
        itr1502_irq_arm(line);
    }
    bsp_irq_restore(pm);
}

/* Highest-priority interrupt: stop the wheels first, decide later. */
void safety_guard_line_irq(void)
{
    if (!s_line_armed) {
        return;
    }
    drv8833_brake();
    s_line_latch = true;
}

void safety_guard_tick_1khz(bool left_on_tape, bool right_on_tape)
{
    /* The watchdog is one-shot: the ADC handler clears AWDIE. Re-arm it in
     * every state, otherwise the tape reflex stays blind for the whole
     * BRAKE + BACKOFF + PIVOT episode (~350 ms). */
    if (s_line_armed) {
        itr1502_irq_arm(true);
    }

    bool tape = left_on_tape || right_on_tape;

    if (s_line_latch) {
        /* A second ISR hit before this clear is the same tape event. */
        s_line_latch = false;
        if (s_state == SG_CLEAR || s_state == SG_TOF_HALT) {
            s_confirm = s_clear = 0;
            enter(SG_LINE_PENDING);
        }
    }

    switch (s_state) {
    case SG_CLEAR:
        if (s_line_armed && tape) {
            /* The watchdog interrupt normally gets here first; this catches
             * a tape that was already under the sensor when it was armed. */
            s_confirm = s_clear = 0;
            enter(SG_LINE_PENDING);
        } else {
            if (s_tof_armed && s_tof_blocked) {
                s_tof_events++;
                enter(SG_TOF_HALT);
            }
        }
        break;

    case SG_LINE_PENDING:
        if (tape) {
            s_clear = 0;
            if (++s_confirm >= LINE_CONFIRM_SAMPLES) {
                s_hit_left = left_on_tape;
                s_hit_right = right_on_tape;
                s_line_events++;
                enter(SG_LINE_BRAKE);
            }
        } else {
            s_confirm = 0;
            if (++s_clear >= LINE_CONFIRM_SAMPLES) {     /* glitch: release */
                enter(SG_CLEAR);
            }
        }
        break;

    case SG_LINE_BRAKE:
        s_hit_left = s_hit_left || left_on_tape;
        s_hit_right = s_hit_right || right_on_tape;
        if (++s_timer_ms >= GUARD_BRAKE_MS) {
            enter(SG_LINE_BACKOFF);
        }
        break;

    case SG_LINE_BACKOFF:
        if (++s_timer_ms >= GUARD_BACKOFF_MS) {
            /* Both sensors on tape: the nose is square to the line, a
             * straight back-off is all that is safe. */
            enter((s_hit_left && s_hit_right) ? SG_CLEAR : SG_LINE_PIVOT);
        }
        break;

    case SG_LINE_PIVOT:
        if (++s_timer_ms >= GUARD_PIVOT_MS) {
            /* The guard must not loop forever on the same tape: count the
             * retries and hand the car back to the operator. */
            if (s_line_retries >= GUARD_LINE_MAX_RETRIES) {
                s_line_retries++;
                enter(SG_LINE_GAVE_UP);
            } else {
                s_line_retries++;
                enter(SG_CLEAR);
            }
        }
        break;

    case SG_TOF_HALT:
        if (!s_tof_armed) {
            enter(SG_CLEAR);
        } else if (!s_tof_blocked) {
            /* Real-car 29/11 fix: require continuous clear for GUARD_TOF_CLEAR_MS
             * so a ToF flickering around 110 mm cannot reset the halt timer forever. */
            if (++s_tof_clear_ms >= GUARD_TOF_CLEAR_MS) {
                enter(SG_CLEAR);
            }
        } else {
            s_tof_clear_ms = 0;
            if (++s_timer_ms >= GUARD_TOF_BLOCK_MS) {
                if (s_tof_retries >= GUARD_TOF_MAX_RETRIES) {
                    enter(SG_TOF_GAVE_UP);
                } else {
                    s_tof_retries++;
                    enter(SG_TOF_BACKOFF);
                }
            }
        }
        break;

    case SG_TOF_BACKOFF:
        if (++s_timer_ms >= GUARD_BACKOFF_MS) {
            enter(SG_CLEAR);
        }
        break;

    case SG_LINE_GAVE_UP:
    case SG_TOF_GAVE_UP:
    default:
        break;
    }
}

bool safety_guard_brake_pending(void) { return s_state == SG_LINE_PENDING || s_line_latch; }

guard_cmd_t safety_guard_command(float *v_left, float *v_right)
{
    switch (s_state) {
    case SG_CLEAR:
        return GUARD_CMD_NONE;

    case SG_LINE_BACKOFF:
        /* Reverse, slower on the side that touched the tape so the nose
         * already swings away from it. */
        *v_left = -GUARD_BACKOFF_CMS * ((s_hit_left && !s_hit_right) ? 0.5f : 1.0f);
        *v_right = -GUARD_BACKOFF_CMS * ((s_hit_right && !s_hit_left) ? 0.5f : 1.0f);
        return GUARD_CMD_VELOCITY;

    case SG_LINE_PIVOT:
        /* Tape on the left: turn right (clockwise), and vice versa. */
        *v_left = s_hit_left ? GUARD_PIVOT_CMS : -GUARD_PIVOT_CMS;
        *v_right = -*v_left;
        return GUARD_CMD_VELOCITY;

    case SG_TOF_BACKOFF:
        *v_left = *v_right = -GUARD_BACKOFF_CMS;
        return GUARD_CMD_VELOCITY;

    default:
        return GUARD_CMD_BRAKE;
    }
}

void safety_guard_tof_unknown(uint8_t sensor, bool close)
{
    if (sensor < TOF_COUNT) {
        s_unknown_close[sensor] = close;
    }
}

void safety_guard_set_diag_halt(uint16_t mm) { s_diag_halt_mm = mm; }

void safety_guard_tof_update(const uint16_t range_mm[], uint8_t count)
{
    bool close = false, all_clear = true;

    for (uint8_t i = 0; i < count && i < TOF_COUNT; i++) {
        bool taught_diag = s_diag_halt_mm != 0U && (i == 0U || i == TOF_COUNT - 1U);
        uint16_t halt = taught_diag ? s_diag_halt_mm : k_halt_mm[i];
        /* A taught run passes close beside things on purpose: waiting for a
         * diagonal to read 3 cm further held the car 11 s next to a bottle. */
        uint16_t clear = taught_diag ? halt : (uint16_t)(halt + TOF_HALT_CLEAR_EXTRA_MM);

        if (range_mm[i] < halt || s_unknown_close[i]) {
            close = true;
        }
        if (range_mm[i] < clear || s_unknown_close[i]) {
            all_clear = false;
        }
    }
    if (close) {
        if (s_tof_streak < 255U) {
            s_tof_streak++;
        }
        if (s_tof_streak >= TOF_HALT_SAMPLES) {
            s_tof_blocked = true;
        }
    } else {
        s_tof_streak = 0;
        if (all_clear) {
            s_tof_blocked = false;
        }
    }
}

bool safety_guard_active(void) { return s_state != SG_CLEAR; }
bool safety_guard_line_armed(void) { return s_line_armed; }
uint16_t safety_guard_line_events(void) { return s_line_events; }
uint16_t safety_guard_tof_events(void) { return s_tof_events; }
bool safety_guard_tof_gave_up(void) { return s_state == SG_TOF_GAVE_UP; }
bool safety_guard_line_gave_up(void) { return s_state == SG_LINE_GAVE_UP; }
uint8_t safety_guard_state(void) { return (uint8_t)s_state; }
