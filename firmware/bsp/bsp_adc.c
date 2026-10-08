/* ADC1, free running:
 *   regular  group: IN4 (PA4, battery divider)
 *   injected group: IN8 (PB0, line left), IN9 (PB1, line right), auto-injected
 *                   after every regular conversion.
 * The analog watchdog guards the injected group only, so a line sensor
 * crossing the tape threshold raises an interrupt within one scan (~40 us)
 * without the battery channel ever tripping it.
 */
#include "bsp.h"

void bsp_adc_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_ADC1_CLK_ENABLE();
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    g.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &g);
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g);

    ADC->CCR = (ADC->CCR & ~ADC_CCR_ADCPRE) | ADC_CCR_ADCPRE_0;   /* PCLK2 / 4 = 21 MHz */

    /* Sample times: 480 cycles for the high-impedance battery divider,
     * 84 cycles for the line sensors. */
    ADC1->SMPR2 = (7U << ADC_SMPR2_SMP4_Pos) | (4U << ADC_SMPR2_SMP8_Pos) | (4U << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0;                                   /* 1 regular conversion */
    ADC1->SQR3 = 4U;                                  /* IN4 */
    /* 2 injected conversions use JSQ3, JSQ4; results land in JDR1, JDR2. */
    ADC1->JSQR = (1U << ADC_JSQR_JL_Pos) | (8U << ADC_JSQR_JSQ3_Pos) | (9U << ADC_JSQR_JSQ4_Pos);
    ADC1->LTR = 0;
    ADC1->HTR = 0x0FFFU;
    ADC1->CR1 = ADC_CR1_SCAN | ADC_CR1_JAUTO | ADC_CR1_JAWDEN;
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_ADON;
    for (volatile uint32_t i = 0; i < 2000U; i++) {}  /* tSTAB */
    ADC1->SR = 0;
    ADC1->CR2 |= ADC_CR2_SWSTART;

    HAL_NVIC_SetPriority(ADC_IRQn, 0, 0);             /* highest: tape reflex */
    HAL_NVIC_EnableIRQ(ADC_IRQn);
}

uint16_t bsp_adc_line_left(void) { return (uint16_t)ADC1->JDR1; }
uint16_t bsp_adc_line_right(void) { return (uint16_t)ADC1->JDR2; }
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
