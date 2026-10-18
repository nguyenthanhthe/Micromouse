/* Board support for the Mircomouse carrier (STM32F401RCT6 Black Pill V3.1).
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

/* ---- GPIO --------------------------------------------------------------- */
void bsp_led_set(bool on);
void bsp_line_led_enable(bool on);    /* PA8: Q2 gate to enable line sensor IR LEDs */
bool bsp_btn_start_down(void);        /* raw, active low on the pin */
bool bsp_btn_mode_down(void);
void bsp_motor_sleep(bool awake);     /* DRV8833 nSLEEP */
void bsp_xshut_write(uint8_t index, bool high);   /* index 0..3 = XSHUT_1..4 */
void bsp_mpu_int_callback(void);      /* weak; MPU_INT rising edge (ISR context) */

/* ---- motor PWM: TIM2 CH1..4, 20 kHz ------------------------------------- */
#define BSP_PWM_MAX 4200U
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

/* ---- USART1 (HC-05) ----------------------------------------------------- */
void   bsp_uart_init(uint32_t baud);
int    bsp_uart_getc(void);                         /* -1 when empty */
size_t bsp_uart_write(const void *data, size_t len); /* non-blocking, drops on overflow */

/* ---- 1 kHz control tick (TIM10) ----------------------------------------- */
void bsp_control_tick_start(void);
void bsp_control_tick_callback(void);  /* weak; called from the timer ISR */

#endif
