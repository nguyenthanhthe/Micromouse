#include "ui.h"

#include "bsp.h"

#define DEBOUNCE_MS 20U
#define FLASH_MS    150U
#define PAUSE_MS    900U

static struct {
    bool down, pressed;
    uint8_t stable_ms;
} s_btn[BTN_COUNT];

static uint16_t s_on_ms, s_off_ms;   /* off_ms == 0: solid */
static uint8_t s_count;              /* > 0: counted flashes */
static uint32_t s_phase_ms;

void ui_update(void)
{
    const bool raw[BTN_COUNT] = { bsp_btn_start_down(), bsp_btn_mode_down() };

    for (int i = 0; i < BTN_COUNT; i++) {
        if (raw[i] == s_btn[i].down) {
            s_btn[i].stable_ms = 0;
        } else if (++s_btn[i].stable_ms >= DEBOUNCE_MS) {
            s_btn[i].down = raw[i];
            s_btn[i].stable_ms = 0;
            if (raw[i]) {
                s_btn[i].pressed = true;
            }
        }
    }

    s_phase_ms++;
    if (s_count > 0U) {
        uint32_t cycle = (uint32_t)s_count * 2U * FLASH_MS + PAUSE_MS;
        uint32_t t = s_phase_ms % cycle;
        bsp_led_set(t < (uint32_t)s_count * 2U * FLASH_MS && (t / FLASH_MS) % 2U == 0U);
    } else if (s_off_ms == 0U) {
        bsp_led_set(s_on_ms != 0U);
    } else {
        bsp_led_set(s_phase_ms % ((uint32_t)s_on_ms + s_off_ms) < s_on_ms);
    }
}

bool ui_pressed(button_t b)
{
    bool p = s_btn[b].pressed;
    s_btn[b].pressed = false;
    return p;
}

bool ui_is_down(button_t b) { return s_btn[b].down; }

void ui_clear_presses(void)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        s_btn[i].pressed = false;
    }
}

void ui_led_solid(bool on)
{
    s_count = 0;
    s_on_ms = on ? 1U : 0U;
    s_off_ms = 0;
}

void ui_led_blink(uint16_t on_ms, uint16_t off_ms)
{
    if (s_count != 0U || s_on_ms != on_ms || s_off_ms != off_ms) {
        s_phase_ms = 0;
    }
    s_count = 0;
    s_on_ms = on_ms;
    s_off_ms = off_ms;
}

void ui_led_count(uint8_t count)
{
    if (s_count != count) {
        s_phase_ms = 0;
    }
    s_count = count;
}
