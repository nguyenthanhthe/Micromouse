/* Clock tree, GPIO, time base and the 1 kHz control tick. */
#include <string.h>

#include "bsp.h"

static bool s_hse_ok;

/* 100 MHz from the 25 MHz HSE; falls back to the 16 MHz HSI if the crystal
 * does not start, so the robot still runs (with a less accurate UART baud). */
static void clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 25;
    osc.PLL.PLLN = 400;
    osc.PLL.PLLP = RCC_PLLP_DIV4;
    osc.PLL.PLLQ = 8;
    s_hse_ok = (HAL_RCC_OscConfig(&osc) == HAL_OK);
    if (!s_hse_ok) {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSEState = RCC_HSE_OFF;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        osc.PLL.PLLM = 16;
        osc.PLL.PLLN = 400;
        osc.PLL.PLLP = RCC_PLLP_DIV4;
        osc.PLL.PLLQ = 8;
        (void)HAL_RCC_OscConfig(&osc);
    }

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;   /* 50 MHz, timers 100 MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV1;   /* 100 MHz */
    (void)HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3);
}

static void gpio_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_SYSCFG_CLK_ENABLE();

    /* Outputs: PA5 MOT_EEP, PA8 LINE_LED_EN, PB10 LED_STATUS, PB12..15 XSHUT_1..4.
     * Note: LED_STATUS on PB10 is active-low (cathode on PB10, anode to +3V3 via R17).
     * Set PB10 high so LED starts OFF.
     * Set PA8 high to enable line sensor IR LEDs via N-FET Q2. */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_PIN_RESET);
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin = GPIO_PIN_5 | GPIO_PIN_8;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_10;
    HAL_GPIO_Init(GPIOB, &g);
    /* XSHUT lines: drive push-pull so STM32 actively drives both HIGH (3V3)
     * and LOW (0V) with crisp transitions for reliable power-up sequencing. */
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOB, &g);

    /* Buttons: PB5/SW3 BTN_MODE active-LOW with the external 10k pull-up of the
     * PCB (press = LOW). PA15/SW4 reads LOW forever (net shorted to GND) and is
     * hard-wired out in bsp_btn_start_down() - kept input, never trusted. */
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_PULLUP;
    g.Pin = GPIO_PIN_15;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_5;
    HAL_GPIO_Init(GPIOB, &g);

    /* PC13 MPU_INT: rising edge = data ready. */
    g.Mode = GPIO_MODE_IT_RISING;
    g.Pull = GPIO_PULLDOWN;
    g.Pin = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOC, &g);
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 4, 0);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* TIM5: 32-bit microsecond counter. */
static void micros_init(void)
{
    __HAL_RCC_TIM5_CLK_ENABLE();
    TIM5->PSC = (2U * HAL_RCC_GetPCLK1Freq() / 1000000U) - 1U;
    TIM5->ARR = 0xFFFFFFFFU;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->CR1 = TIM_CR1_CEN;
}

/* DWT cycle counter: one count per core clock, read by bsp_cycles(). */
static void cycles_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void bsp_init(void)
{
    HAL_Init();
    clock_init();
    gpio_init();
    micros_init();
    cycles_init();
    bsp_pwm_init();
    bsp_encoder_init();
    bsp_adc_init();
    bsp_i2c_init();
    bsp_uart_init(9600U);   /* HM-10 factory default. The hub is the main control link: stability over speed, and 30 Hz commands + 10 Hz telemetry use under 30 % of it */
}

bool bsp_clock_is_hse(void) { return s_hse_ok; }
uint32_t bsp_millis(void) { return HAL_GetTick(); }
uint32_t bsp_micros(void) { return TIM5->CNT; }
void bsp_delay_ms(uint32_t ms) { HAL_Delay(ms); }

/* LED2 hangs from +3V3 through R17; the pin sinks it (active low). */
void bsp_led_set(bool on) { HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, on ? GPIO_PIN_RESET : GPIO_PIN_SET); }
void bsp_line_led_enable(bool on) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, on ? GPIO_PIN_SET : GPIO_PIN_RESET); }
/* SW4 / PA15: reads 0.0V despite the R9 pull-up to +3V3, net shorted to GND - locked out to prevent FSM lockup. */
bool bsp_btn_start_down(void) { return false; }
/* SW3 / PB5: healthy 3.14V pull-up on car, active-LOW (press = pin LOW). */
bool bsp_btn_mode_down(void) { return HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET; }
void bsp_motor_sleep(bool awake) { HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, awake ? GPIO_PIN_SET : GPIO_PIN_RESET); }

void bsp_xshut_write(uint8_t index, bool high)
{
    if (index < 4U) {
        HAL_GPIO_WritePin(GPIOB, (uint16_t)(GPIO_PIN_12 << index), high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

/* ---- 1 kHz control tick on TIM10 ---------------------------------------- */
void bsp_control_tick_start(void)
{
    __HAL_RCC_TIM10_CLK_ENABLE();
    TIM10->PSC = (HAL_RCC_GetPCLK2Freq() / 1000000U) - 1U;
    TIM10->ARR = 1000U - 1U;
    TIM10->EGR = TIM_EGR_UG;
    TIM10->SR = 0;
    TIM10->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);
    TIM10->CR1 = TIM_CR1_CEN;
}

void bsp_iwdg_start(void)
{
    IWDG->KR = 0xCCCCU;          /* Start IWDG counter */
    IWDG->KR = 0x5555U;          /* Unlock write access to PR and RLR */
    IWDG->PR = IWDG_PR_PR_2;     /* Prescaler /64 -> 32 kHz / 64 = 500 Hz (2 ms nominal) */
    IWDG->RLR = 100U - 1U;       /* 100 * 2 ms = ~200 ms timeout */
    IWDG->KR = 0xAAAAU;          /* Reload */
}

void bsp_iwdg_feed(void)
{
    IWDG->KR = 0xAAAAU;          /* Reload counter */
}

/* Sectors 6 and 7, 128 KB each, kept out of ROM by the linker script. */
#define STORE_ADDR(slot)   ((slot) == BSP_STORE_PATH ? 0x08060000U : 0x08040000U)
#define STORE_SECTOR(slot) ((slot) == BSP_STORE_PATH ? FLASH_SECTOR_7 : FLASH_SECTOR_6)

/* A sector erase outlasts the 200 ms watchdog, and the watchdog cannot be
 * stopped: stretch it to 32 s for the write, bsp_iwdg_start() restores it. */
static void iwdg_stretch(void)
{
    uint32_t t0 = HAL_GetTick();

    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 50U) {}
    IWDG->KR = 0x5555U;
    IWDG->PR = IWDG_PR_PR_2 | IWDG_PR_PR_1;   /* /256 -> 125 Hz */
    IWDG->RLR = 4095U;
    /* A reload before RLR has synchronised loads the old 99: at /256 that is
     * 0.8 s, shorter than a slow sector erase, and the car reset mid-write. */
    t0 = HAL_GetTick();
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U && HAL_GetTick() - t0 < 100U) {}
    IWDG->KR = 0xAAAAU;
}

const uint32_t *bsp_store_read(uint8_t slot) { return (const uint32_t *)STORE_ADDR(slot); }

bool bsp_store_write(uint8_t slot, uint32_t magic, uint32_t count, uint32_t crc, const void *data, uint32_t bytes)
{
    FLASH_EraseInitTypeDef e = { 0 };
    uint32_t err = 0U, addr = STORE_ADDR(slot);
    const uint32_t head[3] = { magic, count, crc };
    bool ok;

    iwdg_stretch();
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR | FLASH_FLAG_PGAERR |
                           FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
    e.TypeErase = FLASH_TYPEERASE_SECTORS;
    e.Sector = STORE_SECTOR(slot);
    e.NbSectors = 1U;
    e.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    ok = HAL_FLASHEx_Erase(&e, &err) == HAL_OK;
    if (data != NULL) {
        for (uint32_t i = 0U; ok && i < 3U; i++, addr += 4U) {
            ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, head[i]) == HAL_OK;
        }
        for (uint32_t i = 0U; ok && i < bytes; i += 4U, addr += 4U) {
            uint32_t w = 0xFFFFFFFFU;

            memcpy(&w, (const uint8_t *)data + i, bytes - i < 4U ? bytes - i : 4U);
            ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, w) == HAL_OK;
        }
    }
    HAL_FLASH_Lock();
    bsp_iwdg_start();
    return ok;
}

static bool s_reset_was_nrst;

/* The flags pile up until cleared, and every reset also sets PIN (a power-on
 * sets BOR and PIN too), so the most specific flag wins. A fault shows up as
 * IWDG: fault_stop() stops feeding the watchdog. */
const char *bsp_reset_cause_take(void)
{
    uint32_t csr = RCC->CSR;

    RCC->CSR |= RCC_CSR_RMVF;
    s_reset_was_nrst = false;
    if (csr & RCC_CSR_IWDGRSTF) {
        return "IWDG";
    }
    if (csr & RCC_CSR_WWDGRSTF) {
        return "WWDG";
    }
    if (csr & RCC_CSR_LPWRRSTF) {
        return "LPWR";
    }
    if (csr & RCC_CSR_SFTRSTF) {
        return "SOFT";
    }
    if (csr & RCC_CSR_PORRSTF) {
        return "POWER-ON";
    }
    if (csr & RCC_CSR_BORRSTF) {
        return "BROWNOUT";
    }
    if (csr & RCC_CSR_PINRSTF) {
        s_reset_was_nrst = true;
        return "NRST";
    }
    return "?";
}

bool bsp_reset_was_nrst(void) { return s_reset_was_nrst; }

uint32_t bsp_bkp_read(uint8_t idx)
{
    if (idx >= 20U) {
        return 0U;
    }
    PWR->CR |= PWR_CR_DBP;
    return (&RTC->BKP0R)[idx];
}

void bsp_bkp_write(uint8_t idx, uint32_t val)
{
    if (idx >= 20U) {
        return;
    }
    PWR->CR |= PWR_CR_DBP;
    (&RTC->BKP0R)[idx] = val;
}

/* Called at the end of the tick: the update flag set again means the
 * callback ran for a full period and the next tick is already late. */
bool bsp_control_tick_overrun(void) { return (TIM10->SR & TIM_SR_UIF) != 0U; }

__attribute__((weak)) void bsp_control_tick_callback(void) {}
__attribute__((weak)) void bsp_mpu_int_callback(void) {}

/* ---- interrupt handlers -------------------------------------------------- */
void SysTick_Handler(void) { HAL_IncTick(); }

void TIM1_UP_TIM10_IRQHandler(void)
{
    if (TIM10->SR & TIM_SR_UIF) {
        TIM10->SR = ~TIM_SR_UIF;
        bsp_control_tick_callback();
    }
}

void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR13) {
        EXTI->PR = EXTI_PR_PR13;
        bsp_mpu_int_callback();
    }
}

static void fault_stop(void)
{
    /* Motors off first: outputs low coasts the DRV8833, nSLEEP low disables it. */
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    GPIOA->BSRR = (uint32_t)GPIO_PIN_5 << 16;
    for (;;) {
        GPIOB->ODR ^= GPIO_PIN_10;
        for (volatile uint32_t i = 0; i < 400000U; i++) {}
    }
}

void NMI_Handler(void) { fault_stop(); }
void HardFault_Handler(void) { fault_stop(); }
void MemManage_Handler(void) { fault_stop(); }
void BusFault_Handler(void) { fault_stop(); }
void UsageFault_Handler(void) { fault_stop(); }
void SVC_Handler(void) {}
void DebugMon_Handler(void) {}
void PendSV_Handler(void) {}
