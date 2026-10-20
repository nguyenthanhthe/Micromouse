/* USART1 on PA9 (TX) / PA10 (RX) for the HC-05. Interrupt driven ring buffers:
 * writes never block the control code, they drop bytes when the link is slow.
 */
#include "bsp.h"

#define TX_SIZE 1024U   /* powers of two */
#define RX_SIZE 128U

static volatile uint8_t s_tx[TX_SIZE], s_rx[RX_SIZE];
static volatile uint16_t s_tx_head, s_tx_tail, s_rx_head, s_rx_tail;
static uint32_t s_tx_dropped;   /* main-loop context only, like bsp_uart_write() */

void bsp_uart_init(uint32_t baud)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_USART1_CLK_ENABLE();
    g.Pin = GPIO_PIN_9 | GPIO_PIN_10;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &g);

    USART1->CR1 = 0;
    USART1->BRR = (HAL_RCC_GetPCLK2Freq() + baud / 2U) / baud;
    USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    HAL_NVIC_SetPriority(USART1_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

int bsp_uart_getc(void)
{
    if (s_rx_head == s_rx_tail) {
        return -1;
    }
    uint8_t c = s_rx[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1U) & (RX_SIZE - 1U));
    return c;
}

size_t bsp_uart_write(const void *data, size_t len)
{
    const uint8_t *p = data;
    size_t n = 0;

    while (n < len) {
        uint16_t next = (uint16_t)((s_tx_head + 1U) & (TX_SIZE - 1U));
        if (next == s_tx_tail) {
            break;                       /* full: drop the rest */
        }
        s_tx[s_tx_head] = p[n++];
        s_tx_head = next;
    }
    s_tx_dropped += (uint32_t)(len - n);
    if (n > 0U) {
        USART1->CR1 |= USART_CR1_TXEIE;
    }
    return n;
}

uint32_t bsp_uart_tx_dropped(void) { return s_tx_dropped; }

void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;

    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t c = (uint8_t)USART1->DR;   /* reading DR also clears ORE */
        uint16_t next = (uint16_t)((s_rx_head + 1U) & (RX_SIZE - 1U));
        if ((sr & USART_SR_RXNE) && next != s_rx_tail) {
            s_rx[s_rx_head] = c;
            s_rx_head = next;
        }
    }
    if ((sr & USART_SR_TXE) && (USART1->CR1 & USART_CR1_TXEIE)) {
        if (s_tx_head != s_tx_tail) {
            USART1->DR = s_tx[s_tx_tail];
            s_tx_tail = (uint16_t)((s_tx_tail + 1U) & (TX_SIZE - 1U));
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}
