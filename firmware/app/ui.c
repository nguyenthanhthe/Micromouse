#include "ui.h"

#include "bsp.h"

/* ---- LED pattern timing -------------------------------------------------- */
#define LED_HEARTBEAT_ON_MS   100U
#define LED_HEARTBEAT_OFF_MS  900U
#define LED_STROBE_ON_MS      100U
#define LED_STROBE_OFF_MS     100U
#define LED_FAST_ON_MS         50U
#define LED_FAST_OFF_MS        50U
#define LED_COUNTDOWN_ON_MS   400U
#define LED_COUNTDOWN_OFF_MS  100U
#define LED_COUNT_ON_MS       100U
#define LED_COUNT_OFF_MS      100U
#define LED_COUNT_PAUSE_MS   1000U

/* One independent state machine per button. */
typedef struct {
    bool raw;           /* last raw level from the BSP */
    bool down;          /* debounced level */
    uint32_t raw_ms;    /* when the raw level last changed */
    uint32_t press_ms;  /* when the raw level went down (physical press) */
    uint32_t release_ms;/* when the raw level came up (physical release) */
    bool long_done;     /* the long press of this press already fired */
    bool ev_press;      /* pending "pressed" edge */
    bool ev_click;      /* pending short click */
    bool ev_long;       /* pending long press */
} btn_t;

static btn_t s_btn[BTN_COUNT];

typedef enum { LM_OFF = 0, LM_SOLID, LM_BLINK } led_mode_t;

static led_mode_t s_mode = LM_OFF;
static uint16_t s_on_ms, s_off_ms;
static uint8_t s_count;             /* flashes in the counted overlay */
static bool s_count_active;
static bool s_count_once;           /* the overlay ends after one round */
static uint32_t s_count_ms;         /* phase of the counted overlay */
static bool s_alarm;                /* force the fast strobe */
static uint32_t s_phase_ms;         /* phase of the base pattern */
static uint32_t s_last_ms;
static bool s_time_ready;

/* ------------------------------------------------------------------------ */
static void led_set_mode(led_mode_t m, uint16_t on_ms, uint16_t off_ms)
{
    /* Only a real change restarts the pattern: the state machine asks for
     * its pattern every 10 ms and the phase must not be reset each time. */
    if (s_mode != m || s_on_ms != on_ms || s_off_ms != off_ms) {
        s_mode = m;
        s_on_ms = on_ms;
        s_off_ms = off_ms;
        s_phase_ms = 0;
        s_count_active = false;     /* a new pattern drops the counted overlay */
        s_count_ms = 0;
    }
}

static bool led_level(void)
{
    if (s_count_active && s_count > 0U) {
        uint32_t flash = (uint32_t)LED_COUNT_ON_MS + (uint32_t)LED_COUNT_OFF_MS;
        uint32_t body = (uint32_t)s_count * flash;
        uint32_t t = s_count_ms % (body + (uint32_t)LED_COUNT_PAUSE_MS);

        /* Each flash is LED_COUNT_ON_MS on, LED_COUNT_OFF_MS off; the rest
         * of the cycle is the pause. */
        return (t < body) && ((t % flash) < (uint32_t)LED_COUNT_ON_MS);
    }
    if (s_alarm) {
        return (s_phase_ms % ((uint32_t)LED_FAST_ON_MS + (uint32_t)LED_FAST_OFF_MS)) < LED_FAST_ON_MS;
    }
    switch (s_mode) {
    case LM_SOLID:
        return true;
    case LM_BLINK:
        if ((uint32_t)s_on_ms + (uint32_t)s_off_ms == 0U) {
            return false;
        }
        return (s_phase_ms % ((uint32_t)s_on_ms + (uint32_t)s_off_ms)) < (uint32_t)s_on_ms;
    default:
        return false;
    }
}

static void led_update(uint32_t now)
{
    uint32_t dt;

    if (!s_time_ready) {
        s_time_ready = true;
        s_last_ms = now;
    }
    dt = now - s_last_ms;
    s_last_ms = now;
    if (dt > 1000U) {
        dt = 1000U;          /* a long stall must not fast-forward the pattern */
    }
    s_phase_ms += dt;

    if (s_count_active) {
        uint32_t flash = (uint32_t)LED_COUNT_ON_MS + (uint32_t)LED_COUNT_OFF_MS;
        uint32_t cycle = (uint32_t)s_count * flash + (uint32_t)LED_COUNT_PAUSE_MS;

        s_count_ms += dt;
        if (s_count_once && s_count_ms >= cycle) {
            s_count_active = false;
            s_count_ms = 0;
        }
    }
    bsp_led_set(led_level());
}

/* ------------------------------------------------------------------------ */
void ui_update(void)
{
#if BUTTONS_ENABLE
    /* SW4/PA15 net is shorted to GND ($TEST,BTN verdict) - its logical input
     * is dead. SW3/PB5 is electrically healthy and carries the button
     * functions instead (see app_fsm.c). */
    const bool raw[BTN_COUNT] = { false, bsp_btn_mode_down() };
#else
    const bool raw[BTN_COUNT] = { false, false };
#endif
    uint32_t now = bsp_millis();

    for (int i = 0; i < BTN_COUNT; i++) {
        btn_t *b = &s_btn[i];
        bool settled;

        if (raw[i] != b->raw) {
            b->raw = raw[i];
            b->raw_ms = now;
            if (!raw[i]) {
                b->release_ms = now;      /* the physical release */
            }
        }
        /* Both edges are debounced: a contact that bounces for a few
         * milliseconds must not look like a release. */
        settled = (now - b->raw_ms) >= UI_DEBOUNCE_MS;

        if (!b->down) {
            if (raw[i] && settled) {
                b->down = true;
                b->press_ms = b->raw_ms;     /* the physical press, not the debounce */
                b->long_done = false;
                b->ev_press = true;
            }
        } else if (!raw[i] && settled) {
            /* Released: any press that did not reach long-press is a click. */
            uint32_t held = b->release_ms - b->press_ms;

            b->down = false;
            if (!b->long_done && held >= UI_CLICK_MIN_MS) {
                b->ev_click = true;
            }
        } else if (!b->long_done && (now - b->press_ms) >= UI_LONG_PRESS_MS) {
            b->long_done = true;
            b->ev_long = true;
        }
    }
    led_update(now);
}

bool ui_click(button_t b)
{
    bool v = s_btn[b].ev_click;

    s_btn[b].ev_click = false;
    return v;
}

bool ui_long_press(button_t b)
{
    bool v = s_btn[b].ev_long;

    s_btn[b].ev_long = false;
    return v;
}

bool ui_press_edge(button_t b)
{
    bool v = s_btn[b].ev_press;

    s_btn[b].ev_press = false;
    return v;
}

bool ui_is_down(button_t b) { return s_btn[b].down; }

void ui_clear_events(void)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        s_btn[i].ev_press = false;
        s_btn[i].ev_click = false;
        s_btn[i].ev_long = false;
    }
}

/* ------------------------------------------------------------------------ */
void ui_led_pattern(led_pattern_t p)
{
    switch (p) {
    case LED_PATTERN_OFF:          led_set_mode(LM_OFF, 0U, 0U); break;
    case LED_PATTERN_SOLID:        led_set_mode(LM_SOLID, 0U, 0U); break;
    case LED_PATTERN_HEARTBEAT:    led_set_mode(LM_BLINK, LED_HEARTBEAT_ON_MS, LED_HEARTBEAT_OFF_MS); break;
    case LED_PATTERN_STROBE:       led_set_mode(LM_BLINK, LED_STROBE_ON_MS, LED_STROBE_OFF_MS); break;
    case LED_PATTERN_FAST_STROBE:  led_set_mode(LM_BLINK, LED_FAST_ON_MS, LED_FAST_OFF_MS); break;
    case LED_PATTERN_COUNTDOWN:    led_set_mode(LM_BLINK, LED_COUNTDOWN_ON_MS, LED_COUNTDOWN_OFF_MS); break;
    }
}

void ui_led_blink(uint16_t on_ms, uint16_t off_ms) { led_set_mode(LM_BLINK, on_ms, off_ms); }

void ui_led_solid(bool on) { ui_led_pattern(on ? LED_PATTERN_SOLID : LED_PATTERN_OFF); }

void ui_led_count(uint8_t n)
{
    if (n == 0U) {
        n = 1U;
    } else if (n > UI_LED_COUNT_MAX) {
        n = UI_LED_COUNT_MAX;
    }
    s_count = n;
    s_count_active = true;
    s_count_once = false;
    s_count_ms = 0;
}

void ui_led_count_once(uint8_t n)
{
    ui_led_count(n);
    s_count_once = true;
}

void ui_led_alarm(bool on)
{
    if (s_alarm != on) {
        s_alarm = on;
        s_phase_ms = 0;
    }
}
