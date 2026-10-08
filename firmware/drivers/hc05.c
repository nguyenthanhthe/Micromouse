#include "hc05.h"

#include <stdarg.h>
#include <stdio.h>

#include "bsp.h"

void hc05_init(void)
{
    /* USART1 is brought up by bsp_init(); the module itself needs no setup
     * in data mode (its baud rate is stored with AT+UART). */
}

int hc05_read(void) { return bsp_uart_getc(); }

void hc05_printf(const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) {
        bsp_uart_write(buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1U);
    }
}
