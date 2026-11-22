/* ADC1, free running:
 *   regular  group: IN4 (PA4, battery divider)
 *   injected group: IN8 (PB0, line left / SENS1) and/or IN9 (PB1, line right / SENS2),
 *                   auto-injected after every regular conversion.
 * The analog watchdog guards only the enabled line channel(s), so a line sensor
 * crossing the tape threshold raises an interrupt within one scan (~27 us)
 * without the battery channel or a closed line channel ever tripping it.
 */
#include "bsp.h"
#include "robot_config.h"

void bsp_adc_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    g.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &g);
    /* Keep both PB0 and PB1 in analog no-pull to avoid Schmitt-trigger leakage on unused pin. */
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g);

    ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;   /* PCLK2 / 4 = 25 MHz */

    /* Sample times: 480 cycles for the high-impedance battery divider,
     * 84 cycles for enabled line sensor channel(s). */
#if LINE_LEFT_ENABLE && !LINE_RIGHT_ENABLE
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP8_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    /* JL = 0 -> 1 injected conversion uses JSQ4 (IN8 / PB0), result lands in JDR1. */
    ADC1->JSQR = (0U << ADC_JSQR_JL_Pos) | (8U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    /* Guard IN8 exclusively (AWDSGL=1, AWDCH=8) so broken PB1/IN9 cannot trip the IRQ. */
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN | ADC_CR1_AWDSGL | (8U << ADC_CR1_AWDCH_Pos);
#elif !LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    ADC1->JSQR = (0U << ADC_JSQR_JL_Pos) | (9U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN | ADC_CR1_AWDSGL | (9U << ADC_CR1_AWDCH_Pos);
#elif LINE_LEFT_ENABLE && LINE_RIGHT_ENABLE
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP8_Pos) | (4U << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    /* 2 injected conversions use JSQ3, JSQ4; results land in JDR1, JDR2. */
    ADC1->JSQR = (1U << ADC_JSQR_JL_Pos) | (8U << ADC_JSQR_JSQ3_Pos) | (9U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN;
#else
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    ADC1->JSQR = 0;
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    ADC1->CR1 = ADC_CR1_SCAN;
#endif
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_ADON;
    for (volatile uint32_t i = 0; i < 2000U; i++) {}  /* tSTAB */
    ADC1->SR = 0;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    HAL_NVIC_SetPriority(ADC_IRQn, 0, 0);             /* highest: tape reflex */
    HAL_NVIC_EnableIRQ(ADC_IRQn);
}

uint16_t bsp_adc_line_left(void)
{
#if LINE_LEFT_ENABLE
    return (uint16_t)ADC1->JDR1;
#else
    return 0U;
#endif
}

uint16_t bsp_adc_line_right(void)
{
#if LINE_RIGHT_ENABLE && LINE_LEFT_ENABLE
    return (uint16_t)ADC1->JDR2;
#elif LINE_RIGHT_ENABLE
    return (uint16_t)ADC1->JDR1;
#else
    return 0U;
#endif
}

uint16_t bsp_adc_vbat(void) { return (uint16_t)ADC1->DR; }

void bsp_adc_watchdog_window(uint16_t low, uint16_t high)
{
    ADC1->LTR = low & 0x0FFFU;
    ADC1->HTR = high & 0x0FFFU;
}

void bsp_adc_watchdog_irq(bool enable)
{
    if (enable) {
        ADC1->SR = ~ADC_SR_AWD;
        ADC1->CR1 |= ADC_CR1_AWDIE;
    } else {
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
    }
}

__attribute__((weak)) void bsp_adc_watchdog_callback(void) {}

void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_AWD) && (ADC1->CR1 & ADC_CR1_AWDIE)) {
        /* One shot: the 1 kHz tick confirms the event and re-arms. */
        ADC1->CR1 &= ~ADC_CR1_AWDIE;
        ADC1->SR = ~ADC_SR_AWD;
        bsp_adc_watchdog_callback();
    }
}
