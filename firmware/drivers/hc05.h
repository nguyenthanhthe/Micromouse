/* HC-05 Bluetooth SPP bridge on USART1 (transparent UART, 115200 8N1). */
#ifndef HC05_H
#define HC05_H

void hc05_init(void);
int  hc05_read(void);                                   /* next byte or -1 */
void hc05_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
