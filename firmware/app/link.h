/* Ground-station link protocol over the HM-10 (USART1, 115200 8N1).
 *
 * NMEA-style ASCII, one sentence per line:
 *
 *     $<TAG>[,<field>...]*<CS>\n      CS = XOR of the bytes between '$' and '*',
 *                                     as two upper-case hex digits
 *
 * '#' lines are free text for humans and carry no checksum. Single bytes that
 * are not part of a '$' line (W/A/S/D, '?', ...) are passed through to the
 * manual-drive handler unchanged. ASCII keeps the stream readable by a plain
 * terminal and by the agent's serial_read tool; the checksum catches what the
 * Bluetooth link corrupts. Sentences and commands: docs/TELEMETRY_PROTOCOL.md.
 */
#ifndef LINK_H
#define LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LINK_LINE_MAX        72U     /* longest command body, without '$' and newline */
#define LINK_MAX_ARGS        6U
#define LINK_LINE_TIMEOUT_MS 1000U   /* an unfinished '$' line is dropped after this */

typedef struct {
    uint8_t argc;                    /* 0: the line was malformed or too long */
    char   *argv[LINK_MAX_ARGS];     /* argv[0] is the command, upper-cased */
    bool    has_checksum;
    bool    checksum_ok;
} link_cmd_t;

typedef enum {
    LINK_RX_PASS = 0,                /* not ours: a single-byte command */
    LINK_RX_BUSY,                    /* consumed, line still incomplete */
    LINK_RX_LINE,                    /* *cmd holds a complete line */
} link_rx_t;

void      link_reset(void);
/* Feed one received byte. cmd's strings point into the link's line buffer and
 * stay valid until the next call. */
link_rx_t link_rx_byte(uint8_t c, uint32_t now_ms, link_cmd_t *cmd);

/* Send "$<body>*CS\n"; body is formatted with fmt.c (no leading '$'). */
void link_send(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

uint8_t link_checksum(const char *s, size_t len);
bool    link_streq(const char *a, const char *b);            /* case-insensitive */
/* Decimal without exponent ("-0.045", "28", "+1.5"); no strtof, which
 * would link in newlib's heap-using strtod. */
bool    link_parse_float(const char *s, float *out);
bool    link_parse_uint(const char *s, uint32_t *out);
/* Fixed 5 decimals ("0.04500"), enough for every tunable parameter. */
int     link_format_float(char *buf, size_t size, float v);

#endif
