/* TIM2 CH1..4 on PA0..PA3: four phase-locked 20 kHz PWM outputs for the DRV8833. */
#include "bsp.h"

void bsp_pwm_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_TIM2_CLK_ENABLE();
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLDOWN;          /* motors coast while the MCU is in reset */
    g.Speed = GPIO_SPEED_FREQ_MEDIUM;
    g.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(GPIOA, &g);

    TIM2->PSC = 0;
    TIM2->ARR = BSP_PWM_MAX - 1U;    /* 100 MHz / 5000 = 20 kHz */
    /* PWM mode 1 with preload on all four channels. */
    TIM2->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (6U << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE;
    TIM2->CCMR2 = (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE | (6U << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;
    TIM2->CCR1 = TIM2->CCR2 = TIM2->CCR3 = TIM2->CCR4 = 0;
    TIM2->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E | TIM_CCER_CC4E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void bsp_pwm_set(uint16_t in1, uint16_t in2, uint16_t in3, uint16_t in4)
{
    TIM2->CCR1 = in1 > BSP_PWM_MAX ? BSP_PWM_MAX : in1;
    TIM2->CCR2 = in2 > BSP_PWM_MAX ? BSP_PWM_MAX : in2;
    TIM2->CCR3 = in3 > BSP_PWM_MAX ? BSP_PWM_MAX : in3;
    TIM2->CCR4 = in4 > BSP_PWM_MAX ? BSP_PWM_MAX : in4;
}
