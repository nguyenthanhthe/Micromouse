#include "hm10.h"

#include <stdarg.h>

#include "bsp.h"
#include "fmt.h"

void hm10_init(void)
{
    /* Cố định tên BLE thành UET-Team16 khi khởi động (khi module chưa kết nối BLE).
     * HM-10 và clone AT-09/BT05 chỉ nhận AT khi chưa kết nối (đèn nháy).
     * Thử các cú pháp phổ biến để đảm bảo module lưu tên mới vào EEPROM. */
    bsp_delay_ms(150);
    hm10_write("AT+NAME=UET-Team16\r\n", 20);
    bsp_delay_ms(50);
    hm10_write("AT+NAMEUET-Team16\r\n", 19);
    bsp_delay_ms(50);
    hm10_write("AT+NAMEUET-Team16", 17);
    bsp_delay_ms(50);
    hm10_write("AT+RESET\r\n", 10);
    bsp_delay_ms(100);

    /* Dọn sạch mọi phản hồi (OK, OK+Set...) để RX buffer bắt đầu ở trạng thái tinh khiết */
    while (hm10_read() >= 0) {}
}

int hm10_read(void) { return bsp_uart_getc(); }

void hm10_write(const char *data, size_t len) { (void)bsp_uart_write(data, len); }

void hm10_printf(const char *fmt, ...)
{
    char buf[160];
    va_list ap;

    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) {
        hm10_write(buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1U);
    }
}
