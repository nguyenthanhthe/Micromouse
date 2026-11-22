#include "link.h"

#include <math.h>
#include <stdarg.h>

#include "fmt.h"
#include "hm10.h"

static char s_line[LINK_LINE_MAX + 1U];
static uint8_t s_len;
static bool s_active, s_overflow;
static uint32_t s_start_ms;

static char upper(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c; }

static int hex_val(char c)
{
    c = upper(c);
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

uint8_t link_checksum(const char *s, size_t len)
{
    uint8_t cs = 0;

    for (size_t i = 0; i < len; i++) {
        cs ^= (uint8_t)s[i];
    }
    return cs;
}

bool link_streq(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        if (upper(*a) != upper(*b)) {
            return false;
        }
    }
    return *a == *b;
}

void link_reset(void)
{
    s_active = false;
    s_len = 0;
    s_overflow = false;
}

/* Split s_line in place: checksum suffix, then comma-separated fields. */
static void parse_line(link_cmd_t *cmd)
{
    size_t body = s_len;

    cmd->argc = 0;
    cmd->has_checksum = false;
    cmd->checksum_ok = false;

    for (size_t i = 0; i < s_len; i++) {
        if (s_line[i] == '*') {
            body = i;
            cmd->has_checksum = true;
            /* Exactly two hex digits must follow the '*', then end of line. */
            if (i + 3U == s_len) {
                int hi = hex_val(s_line[i + 1U]), lo = hex_val(s_line[i + 2U]);
                cmd->checksum_ok = hi >= 0 && lo >= 0 &&
                                   link_checksum(s_line, i) == (uint8_t)((hi << 4) | lo);
            }
            break;
        }
    }
    s_line[body] = '\0';
    if (body == 0U) {
        return;
    }

    char *p = s_line;
    cmd->argv[cmd->argc++] = p;
    for (; *p != '\0'; p++) {
        if (*p == ',') {
            *p = '\0';
            if (cmd->argc < LINK_MAX_ARGS) {
                cmd->argv[cmd->argc++] = p + 1;
            }
        }
    }
    for (p = cmd->argv[0]; *p != '\0'; p++) {
        *p = upper(*p);
    }
}

link_rx_t link_rx_byte(uint8_t c, uint32_t now_ms, link_cmd_t *cmd)
{
    if (s_active && now_ms - s_start_ms > LINK_LINE_TIMEOUT_MS) {
        s_active = false;           /* a stray '$' must not swallow the drive keys */
    }
    if (c == '$') {                 /* (re)start a line, even mid-line */
        s_active = true;
        s_len = 0;
        s_overflow = false;
        s_start_ms = now_ms;
        return LINK_RX_BUSY;
    }
    if (!s_active) {
        return LINK_RX_PASS;
    }
    if (c == '\r' || c == '\n') {
        s_active = false;
        if (s_overflow) {
            cmd->argc = 0;
            cmd->has_checksum = cmd->checksum_ok = false;
        } else {
            s_line[s_len] = '\0';
            parse_line(cmd);
        }
        return LINK_RX_LINE;
    }
    if (s_len < LINK_LINE_MAX) {
        s_line[s_len++] = (char)c;
    } else {
        s_overflow = true;
    }
    return LINK_RX_BUSY;
}

void link_send(const char *fmt, ...)
{
    char buf[1U + 120U + 5U];       /* '$' + body + "*CS\n" + NUL */
    va_list ap;

    buf[0] = '$';
    va_start(ap, fmt);
    int n = fmt_vsnprintf(buf + 1, 121U, fmt, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    size_t body = (size_t)n < 120U ? (size_t)n : 120U;   /* truncated sentences still get a valid frame */
    uint8_t cs = link_checksum(buf + 1, body);
    static const char hex[] = "0123456789ABCDEF";
    size_t k = 1U + body;
    buf[k++] = '*';
    buf[k++] = hex[cs >> 4];
    buf[k++] = hex[cs & 0x0FU];
    buf[k++] = '\n';
    hm10_write(buf, k);
}

bool link_parse_uint(const char *s, uint32_t *out)
{
    uint32_t v = 0;

    if (s == NULL || *s == '\0') {
        return false;
    }
    for (; *s != '\0'; s++) {
        if (*s < '0' || *s > '9' || v > 429496728U) {
            return false;
        }
        v = v * 10U + (uint32_t)(*s - '0');
    }
    *out = v;
    return true;
}

bool link_parse_float(const char *s, float *out)
{
    bool neg = false, digits = false;
    uint32_t ip = 0, fp = 0, scale = 1;

    if (s == NULL) {
        return false;
    }
    if (*s == '+' || *s == '-') {
        neg = *s == '-';
        s++;
    }
    for (; *s >= '0' && *s <= '9'; s++) {
        if (ip > 9999999U) {
            return false;               /* far outside every parameter range */
        }
        ip = ip * 10U + (uint32_t)(*s - '0');
        digits = true;
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) {
            if (scale < 10000000U) {    /* 7 decimals; the rest is below float precision */
                fp = fp * 10U + (uint32_t)(*s - '0');
                scale *= 10U;
            }
            digits = true;
        }
    }
    if (!digits || *s != '\0') {
        return false;
    }
    float v = (float)ip + (float)fp / (float)scale;
    *out = neg ? -v : v;
    return true;
}

int link_format_float(char *buf, size_t size, float v)
{
    if (!(v == v)) {
        return fmt_snprintf(buf, size, "0.00000");
    }
    if (v > 20000.0f) {
        v = 20000.0f;
    } else if (v < -20000.0f) {
        v = -20000.0f;
    }
    bool neg = v < 0.0f;
    long q = lroundf((neg ? -v : v) * 100000.0f);

    return fmt_snprintf(buf, size, "%s%ld.%05ld", neg ? "-" : "", q / 100000L, q % 100000L);
}
