/* Bounded printf subset for the telemetry link.
 *
 * Supports %d %i %u %x %X %c %s %%, an optional '0' flag, a field width and
 * the 'l' length modifier - everything the firmware prints. No floats, no
 * heap and no newlib reentrancy struct: newlib's vsnprintf links in
 * malloc/realloc, this keeps the image allocation-free. Output is always
 * NUL-terminated; the return value is the length that would have been
 * written, like snprintf.
 */
#ifndef FMT_H
#define FMT_H

#include <stdarg.h>
#include <stddef.h>

int fmt_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int fmt_snprintf(char *buf, size_t size, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

#endif
