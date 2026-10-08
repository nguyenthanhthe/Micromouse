/* Hardware quadrature decoding (x4): TIM3 on PA6/PA7 (left), TIM4 on PB6/PB7 (right). */
#include "bsp.h"

static uint16_t s_last_left, s_last_right;

static void encoder_timer_init(TIM_TypeDef *tim)
{
    tim->PSC = 0;
    tim->ARR = 0xFFFFU;
    /* TI1/TI2 mapped to IC1/IC2 with a short digital filter against motor noise. */
    tim->CCMR1 = (1U << TIM_CCMR1_CC1S_Pos) | (1U << TIM_CCMR1_CC2S_Pos) |
                 (3U << TIM_CCMR1_IC1F_Pos) | (3U << TIM_CCMR1_IC2F_Pos);
    tim->CCER = 0;
    tim->SMCR = 3U << TIM_SMCR_SMS_Pos;   /* encoder mode 3: count on both inputs */
    tim->CNT = 0;
    tim->CR1 = TIM_CR1_CEN;
}

void bsp_encoder_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_TIM4_CLK_ENABLE();

    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF2_TIM3;
    g.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    HAL_GPIO_Init(GPIOA, &g);
    g.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(GPIOB, &g);

    encoder_timer_init(TIM3);
    encoder_timer_init(TIM4);
    s_last_left = s_last_right = 0;
}

int16_t bsp_encoder_left_delta(void)
{
    uint16_t now = (uint16_t)TIM3->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_left);
    s_last_left = now;
    return d;
}

int16_t bsp_encoder_right_delta(void)
{
    uint16_t now = (uint16_t)TIM4->CNT;
    int16_t d = (int16_t)(uint16_t)(now - s_last_right);
    s_last_right = now;
    return d;
}
