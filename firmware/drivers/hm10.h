/* HM-10 Bluetooth BLE bridge on USART1 (transparent UART, 115200 8N1). */
#ifndef HM10_H
#define HM10_H

#include <stddef.h>

void hm10_init(void);
int  hm10_read(void);                                   /* next byte or -1 */
void hm10_write(const char *data, size_t len);          /* non-blocking, drops on overflow */
void hm10_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
