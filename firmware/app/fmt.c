#include "fmt.h"

#include <stdbool.h>

typedef struct {
    char *buf;
    size_t size, len;
} out_t;

static void put(out_t *o, char c)
{
    if (o->len + 1U < o->size) {
        o->buf[o->len] = c;
    }
    o->len++;
}

static void put_uint(out_t *o, unsigned long v, unsigned base, bool upper, bool neg, unsigned width, char pad)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[11];   /* 2^32 - 1 in decimal is 10 digits */
    unsigned n = 0;

    do {
        tmp[n++] = digits[v % base];
        v /= base;
    } while (v != 0U && n < sizeof tmp);

    unsigned total = n + (neg ? 1U : 0U);
    if (neg && pad == '0') {
        put(o, '-');                 /* -0042, not 00-42 */
    }
    for (; total < width; total++) {
        put(o, pad);
    }
    if (neg && pad != '0') {
        put(o, '-');
    }
    while (n > 0U) {
        put(o, tmp[--n]);
    }
}

int fmt_vsnprintf(char *buf, size_t size, const char *f, va_list ap)
{
    out_t o = { buf, size, 0 };

    for (; *f != '\0'; f++) {
        if (*f != '%') {
            put(&o, *f);
            continue;
        }
        f++;
        char pad = ' ';
        unsigned width = 0;
        bool lng = false;
        if (*f == '0') {
            pad = '0';
            f++;
        }
        while (*f >= '0' && *f <= '9') {
            width = width * 10U + (unsigned)(*f - '0');
            f++;
        }
        if (*f == 'l') {
            lng = true;
            f++;
        }
        switch (*f) {
        case 'd':
        case 'i': {
            long v = lng ? va_arg(ap, long) : (long)va_arg(ap, int);
            unsigned long mag = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
            put_uint(&o, mag, 10U, false, v < 0, width, pad);
            break;
        }
        case 'u':
            put_uint(&o, lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 10U, false, false, width, pad);
            break;
        case 'x':
        case 'X':
            put_uint(&o, lng ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 16U, *f == 'X', false, width, pad);
            break;
        case 'c':
            put(&o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            for (s = s ? s : "(null)"; *s != '\0'; s++) {
                put(&o, *s);
            }
            break;
        }
        case '%':
            put(&o, '%');
            break;
        case '\0':
            f--;                     /* lone '%' at the end: let the loop stop */
            break;
        default:
            put(&o, '%');
            put(&o, *f);
            break;
        }
    }
    if (size > 0U) {
        buf[o.len < size ? o.len : size - 1U] = '\0';
    }
    return (int)o.len;
}

int fmt_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
