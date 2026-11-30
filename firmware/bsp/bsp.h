/* Board support for the Mircomouse carrier (STM32F411CEU6 Black Pill V3.1).
 * Pin map: docs/GPIO_MAP.md.
 */
#ifndef BSP_H
#define BSP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4xx_hal.h"

/* ---- system / time ----------------------------------------------------- */
void     bsp_init(void);              /* clocks, GPIO, timers, ADC, I2C, USART */
bool     bsp_clock_is_hse(void);      /* false: running on the HSI fallback */
uint32_t bsp_millis(void);
uint32_t bsp_micros(void);            /* free-running, wraps after ~71 min */
void     bsp_delay_ms(uint32_t ms);
void     bsp_iwdg_start(void);        /* Independent Watchdog ~200ms */
void     bsp_iwdg_feed(void);
/* Taught path in flash sector 7, parameters in sector 6. Writing stalls the CPU and every interrupt for
 * 1-2 s, so the wheels must be braked first. A NULL data only erases. */
#define BSP_STORE_PATH   0U
#define BSP_STORE_PARAMS 1U
bool     bsp_store_write(uint8_t slot, uint32_t magic, uint32_t count, uint32_t crc, const void *data, uint32_t bytes);
const uint32_t *bsp_store_read(uint8_t slot);    /* { magic, count, crc, data... } */
const char *bsp_reset_cause_take(void); /* why we restarted; clears the flags, call once */
bool        bsp_reset_was_nrst(void);   /* true when the last reset was an NRST pin press */
uint32_t    bsp_bkp_read(uint8_t idx);  /* RTC backup register 0..19 (survives NRST while PWR stays on) */
void        bsp_bkp_write(uint8_t idx, uint32_t val);

/* DWT cycle counter (100 MHz core clock): for loop-budget measurement. */
static inline uint32_t bsp_cycles(void) { return DWT->CYCCNT; }
static inline uint32_t bsp_cycles_per_us(void) { return SystemCoreClock / 1000000U; }

/* Nestable critical section: mask every interrupt, restore the previous
 * PRIMASK (so it is safe to call from code that already masked them). */
static inline uint32_t bsp_irq_save(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}
static inline void bsp_irq_restore(uint32_t primask) { __set_PRIMASK(primask); }

/* ---- GPIO --------------------------------------------------------------- */
void bsp_led_set(bool on);
void bsp_line_led_enable(bool on);    /* PA8: Q2 gate to enable line sensor IR LEDs */
bool bsp_btn_start_down(void);        /* raw, active low on the pin */
bool bsp_btn_mode_down(void);
void bsp_motor_sleep(bool awake);     /* DRV8833 nSLEEP */
void bsp_xshut_write(uint8_t index, bool high);   /* index 0..3 = XSHUT_1..4 */
void bsp_mpu_int_callback(void);      /* weak; MPU_INT rising edge (ISR context) */

/* ---- motor PWM: TIM2 CH1..4, 20 kHz ------------------------------------- */
#define BSP_PWM_MAX 5000U
void bsp_pwm_init(void);
void bsp_pwm_set(uint16_t in1, uint16_t in2, uint16_t in3, uint16_t in4);

/* ---- quadrature encoders: TIM3 (left), TIM4 (right) --------------------- */
void    bsp_encoder_init(void);
int16_t bsp_encoder_left_delta(void);  /* counts since the previous call */
int16_t bsp_encoder_right_delta(void);

/* ---- ADC1: line sensors (injected, watchdog) + battery (regular) -------- */
void     bsp_adc_init(void);
uint16_t bsp_adc_line_left(void);
uint16_t bsp_adc_line_right(void);
uint16_t bsp_adc_vbat(void);
void     bsp_adc_watchdog_window(uint16_t low, uint16_t high);
void     bsp_adc_watchdog_irq(bool enable);
void     bsp_adc_watchdog_callback(void);  /* weak; a line sample left the window (ISR) */

/* ---- I2C1, 400 kHz ------------------------------------------------------ */
void bsp_i2c_init(void);
bool bsp_i2c_write(uint8_t addr7, uint8_t reg, const uint8_t *data, uint16_t len);
bool bsp_i2c_read(uint8_t addr7, uint8_t reg, uint8_t *data, uint16_t len);
uint32_t bsp_i2c_error_count(void);
uint32_t bsp_i2c_busy_us(void);       /* cumulative time spent inside transfers */

/* ---- USART1 (HM-10) ----------------------------------------------------- */
void   bsp_uart_init(uint32_t baud);
int    bsp_uart_getc(void);                         /* -1 when empty */
size_t bsp_uart_write(const void *data, size_t len); /* non-blocking, drops on overflow */
uint32_t bsp_uart_tx_dropped(void);                 /* bytes lost to a full TX ring */

/* ---- 1 kHz control tick (TIM10) ----------------------------------------- */
void bsp_control_tick_start(void);
void bsp_control_tick_callback(void);  /* weak; called from the timer ISR */
bool bsp_control_tick_overrun(void);   /* the next tick is already pending */

#endif
