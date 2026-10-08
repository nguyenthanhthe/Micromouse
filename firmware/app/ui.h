/* Buttons (20 ms debounce) and the status LED. */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { BTN_START = 0, BTN_MODE = 1, BTN_COUNT } button_t;

void ui_update(void);                    /* call every millisecond */
bool ui_pressed(button_t b);             /* true once per press */
bool ui_is_down(button_t b);
void ui_clear_presses(void);

void ui_led_solid(bool on);
void ui_led_blink(uint16_t on_ms, uint16_t off_ms);
/* `count` short flashes, a pause, repeat - used to show a checkpoint number. */
void ui_led_count(uint8_t count);

#endif
