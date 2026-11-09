/* Two-button user interface: gesture recognition and the status LED.
 *
 * The buttons are read through the BSP (the pin polarity is handled there),
 * so this module never touches a pin itself. Nothing blocks: the LED
 * patterns come from a millisecond phase counter and the button events are
 * consumed by the reader, so the 10 Hz state machine never misses or repeats
 * an event.
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BTN_START = 0, BTN_MODE = 1, BTN_COUNT } button_t;

/* Gesture timings, milliseconds. */
#define UI_DEBOUNCE_MS     10U    /* snappy 10 ms debounce */
#define UI_CLICK_MIN_MS    10U    /* minimum 10 ms click */
#define UI_CLICK_MAX_MS    1000U  /* generous 1.0 s window for human button press */
#define UI_LONG_PRESS_MS   500U   /* held 500 ms: snappy standalone run start */

/* Call once per millisecond from the main loop. */
void ui_update(void);

/* Short click: pressed and released within UI_CLICK_MIN..UI_CLICK_MAX_MS.
 * The event is consumed by the read, so it fires exactly once per click. */
bool ui_click(button_t b);
/* Long press: the button was held for at least UI_LONG_PRESS_MS. The event
 * fires while the button is still down. */
bool ui_long_press(button_t b);
/* The press itself (already debounced), consumed by the read: react on the
 * way down, e.g. an emergency stop. */
bool ui_press_edge(button_t b);
/* The button is held right now (debounced). */
bool ui_is_down(button_t b);
/* Drop every pending event: used when a state change invalidates them. */
void ui_clear_events(void);

/* ---- LED -----------------------------------------------------------------
 * One LED, a few named patterns. ui_update() refreshes them; nothing here
 * waits.
 */
typedef enum {
    LED_PATTERN_OFF = 0,
    LED_PATTERN_SOLID,        /* steady on: ready */
    LED_PATTERN_HEARTBEAT,    /* 100 ms on / 900 ms off: running */
    LED_PATTERN_STROBE,       /* 100 / 100 ms (5 Hz): calibrating */
    LED_PATTERN_FAST_STROBE,  /* 50 / 50 ms (10 Hz): error */
    LED_PATTERN_COUNTDOWN,    /* 400 / 100 ms: start delay, mostly on */
} led_pattern_t;

#define UI_LED_COUNT_MAX 24U   /* the arena has 24 part lines */

void ui_led_pattern(led_pattern_t p);
void ui_led_blink(uint16_t on_ms, uint16_t off_ms);   /* custom timing */
void ui_led_solid(bool on);
/* N flashes + a 1 s pause, repeating until another pattern is set. */
void ui_led_count(uint8_t n);
/* One round of N flashes + a 1 s pause, then the base pattern again. */
void ui_led_count_once(uint8_t n);
/* Force the fast strobe (battery / emergency) on top of the base pattern. */
void ui_led_alarm(bool on);

#endif
