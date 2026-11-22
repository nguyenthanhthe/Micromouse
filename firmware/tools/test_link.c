/* Host unit test for the ground-station link: fmt.c, link.c and params.c,
 * compiled for the PC exactly as they run on the robot (no hardware needed).
 * Checksum vectors were computed independently in Python (tools/mm_link.py).
 *
 *   cd firmware
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Iapp -Icontrol -Idrivers tools/test_link.c
 *       app/fmt.c app/link.c control/params.c -lm -o build/test_link
 *   build/test_link
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fmt.h"
#include "link.h"
#include "params.h"

static int s_fail, s_pass;
static char s_tx[512];
static size_t s_tx_len;

/* Stand-in for the UART: capture what link_send() would transmit. */
void hm10_write(const char *data, size_t len)
{
    if (s_tx_len + len < sizeof s_tx) {
        memcpy(s_tx + s_tx_len, data, len);
        s_tx_len += len;
        s_tx[s_tx_len] = '\0';
    }
}

#define CHECK(cond, ...)                                    \
    do {                                                    \
        if (cond) {                                         \
            s_pass++;                                       \
        } else {                                            \
            s_fail++;                                       \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);     \
            printf(__VA_ARGS__);                            \
            printf("\n");                                   \
        }                                                   \
    } while (0)

static void check_fmt(const char *want, const char *f, ...)
{
    char got[64];
    va_list ap;

    va_start(ap, f);
    fmt_vsnprintf(got, sizeof got, f, ap);
    va_end(ap);
    CHECK(strcmp(got, want) == 0, "fmt \"%s\": got \"%s\", want \"%s\"", f, got, want);
}

static void test_fmt(void)
{
    char small[6];

    check_fmt("42", "%d", 42);
    check_fmt("-42", "%d", -42);
    check_fmt("-2147483648", "%ld", (long)(-2147483647L - 1L));
    check_fmt("4294967295", "%lu", 4294967295UL);
    check_fmt("0x1F", "0x%X", 31U);
    check_fmt("ff", "%x", 255U);
    check_fmt("007", "%03d", 7);
    check_fmt("-07", "%03d", -7);
    check_fmt("  7", "%3u", 7U);
    check_fmt("a,b c%", "%c,%s %s%%", 'a', "b", "c");
    check_fmt("12.5s", "%lu.%lus", 12UL, 5UL);    /* app_fsm prints tenths this way */

    int n = fmt_snprintf(small, sizeof small, "%s", "abcdefgh");
    CHECK(n == 8 && strcmp(small, "abcde") == 0, "truncation: n=%d buf=\"%s\"", n, small);
}

/* Feed a whole string; return the result of the last byte. */
static link_rx_t feed(const char *s, uint32_t now, link_cmd_t *cmd)
{
    link_rx_t r = LINK_RX_PASS;

    for (; *s != '\0'; s++) {
        r = link_rx_byte((uint8_t)*s, now, cmd);
    }
    return r;
}

static void test_rx(void)
{
    link_cmd_t c;

    link_reset();
    CHECK(link_checksum("PING", 4) == 0x10, "checksum PING");
    CHECK(link_checksum("SET,KP,0.05", 11) == 0x42, "checksum SET");

    CHECK(link_rx_byte('W', 0, &c) == LINK_RX_PASS, "drive key passes through");

    CHECK(feed("$PING*10\n", 0, &c) == LINK_RX_LINE, "ping line");
    CHECK(c.argc == 1 && strcmp(c.argv[0], "PING") == 0 && c.has_checksum && c.checksum_ok, "ping parsed");

    /* The checksum covers the bytes as sent: lower-case "set" flips bit 0x20
     * three times, so 0x42 becomes 0x62. */
    CHECK(feed("$set,KP,0.05*62\r", 0, &c) == LINK_RX_LINE, "set line, CR terminated");
    CHECK(c.argc == 3 && strcmp(c.argv[0], "SET") == 0 && strcmp(c.argv[1], "KP") == 0 &&
          strcmp(c.argv[2], "0.05") == 0 && c.checksum_ok, "set parsed, command upper-cased");
    feed("$set,KP,0.05*42\n", 0, &c);
    CHECK(!c.checksum_ok, "checksum of the upper-cased text is not accepted for lower-case input");

    feed("$PING*11\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "wrong checksum rejected");
    feed("$PING*1\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "one hex digit rejected");
    feed("$PING*10X\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "trailing garbage rejected");
    feed("$PING*1g\n", 0, &c);
    CHECK(c.has_checksum && !c.checksum_ok, "non-hex rejected");
    feed("$STOP\n", 0, &c);
    CHECK(c.argc == 1 && !c.has_checksum, "missing checksum flagged");
    feed("$GET*56\n", 0, &c);
    CHECK(c.checksum_ok, "GET");
    feed("$tlm,50*5c\n", 0, &c);
    CHECK(c.checksum_ok && strcmp(c.argv[1], "50") == 0, "lower-case hex digits accepted");

    /* A new '$' restarts the line: the garbage before it is discarded. */
    CHECK(feed("$GARB$PING*10\n", 0, &c) == LINK_RX_LINE && c.checksum_ok && strcmp(c.argv[0], "PING") == 0,
          "restart on '$'");

    /* A stray '$' must not swallow drive keys forever. */
    link_reset();
    link_rx_byte('$', 0, &c);
    CHECK(link_rx_byte('W', 10, &c) == LINK_RX_BUSY, "inside a line: consumed");
    CHECK(link_rx_byte('W', 10 + LINK_LINE_TIMEOUT_MS + 1, &c) == LINK_RX_PASS, "timed-out line releases keys");

    /* Over-long lines come back as malformed, not truncated commands. */
    char longline[LINK_LINE_MAX + 20];
    memset(longline, 'A', sizeof longline);
    longline[0] = '$';
    longline[sizeof longline - 2] = '\n';
    longline[sizeof longline - 1] = '\0';
    CHECK(feed(longline, 0, &c) == LINK_RX_LINE && c.argc == 0, "overflow -> argc 0");

    feed("$\n", 0, &c);
    CHECK(c.argc == 0, "empty line -> argc 0");

    feed("$A,B,C,D,E,F,G,H*00\n", 0, &c);
    CHECK(c.argc == LINK_MAX_ARGS, "argument count capped (%u)", c.argc);
}

static void test_send(void)
{
    s_tx_len = 0;
    link_send("ACK,PING,%lu", 1234UL);
    CHECK(strcmp(s_tx, "$ACK,PING,1234*5D\n") == 0, "framing: got \"%s\"", s_tx);

    s_tx_len = 0;
    link_send("T,%d,%d,%d", 1, 2, 3);
    CHECK(strcmp(s_tx, "$T,1,2,3*48\n") == 0, "framing T: got \"%s\"", s_tx);

    /* Round trip: what the robot sends, the robot's own parser accepts. */
    link_cmd_t c;
    link_reset();
    CHECK(feed(s_tx, 0, &c) == LINK_RX_LINE && c.checksum_ok && c.argc == 4, "round trip");

    /* Oversized bodies are truncated but still framed with a valid checksum. */
    char big[200];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    s_tx_len = 0;
    link_send("%s", big);
    size_t n = strlen(s_tx);
    CHECK(n == 1 + 120 + 4 && s_tx[n - 1] == '\n' && s_tx[n - 4] == '*', "truncated frame (len %zu)", n);
}

static void test_numbers(void)
{
    float v;
    uint32_t u;
    char buf[24];

    CHECK(link_parse_float("0.045", &v) && fabsf(v - 0.045f) < 1e-7f, "0.045");
    CHECK(link_parse_float("-1.5", &v) && v == -1.5f, "-1.5");
    CHECK(link_parse_float("+28", &v) && v == 28.0f, "+28");
    CHECK(link_parse_float(".5", &v) && v == 0.5f, ".5");
    CHECK(link_parse_float("3.", &v) && v == 3.0f, "3.");
    CHECK(link_parse_float("0.0645000001", &v) && fabsf(v - 0.0645f) < 1e-6f, "extra decimals ignored");
    CHECK(!link_parse_float("", &v), "empty");
    CHECK(!link_parse_float("-", &v), "sign only");
    CHECK(!link_parse_float(".", &v), "dot only");
    CHECK(!link_parse_float("1e3", &v), "exponent rejected");
    CHECK(!link_parse_float("1.2.3", &v), "two dots");
    CHECK(!link_parse_float("nan", &v), "nan");
    CHECK(!link_parse_float("99999999999", &v), "huge");

    CHECK(link_parse_uint("100", &u) && u == 100U, "uint 100");
    CHECK(!link_parse_uint("-1", &u) && !link_parse_uint("", &u) && !link_parse_uint("12a", &u), "uint junk");
    CHECK(!link_parse_uint("99999999999", &u), "uint overflow");

    link_format_float(buf, sizeof buf, 0.045f);
    CHECK(strcmp(buf, "0.04500") == 0, "format 0.045 -> %s", buf);
    link_format_float(buf, sizeof buf, -1.25f);
    CHECK(strcmp(buf, "-1.25000") == 0, "format -1.25 -> %s", buf);
    link_format_float(buf, sizeof buf, 28.0f);
    CHECK(strcmp(buf, "28.00000") == 0, "format 28 -> %s", buf);
    link_format_float(buf, sizeof buf, 0.0645f);
    CHECK(strcmp(buf, "0.06450") == 0, "format 0.0645 -> %s", buf);
}

static void test_params(void)
{
    float v, lo, hi;

    params_reset();
    CHECK(params_get("kp", &v) && v == 0.045f, "default KP, case-insensitive");
    CHECK(params_set("KP", 0.06f) && params()->pid_kp == 0.06f, "set KP");
    CHECK(!params_set("KP", -0.1f) && params()->pid_kp == 0.06f, "below range rejected, value kept");
    CHECK(!params_set("KP", 5.0f), "above range rejected");
    CHECK(!params_set("KP", NAN), "NaN rejected");
    CHECK(!params_set("NOPE", 1.0f) && !params_get("NOPE", &v), "unknown name");
    CHECK(params_range("CRUISE", &lo, &hi) && lo == 0.0f && hi == 80.0f, "range lookup");
    params_reset();
    CHECK(params()->pid_kp == 0.045f, "reset restores defaults");

    /* Every table entry must be reachable by name and start inside its range. */
    for (uint8_t i = 0; i < params_count(); i++) {
        CHECK(params_get(params_name(i), &v) && params_range(params_name(i), &lo, &hi) && v >= lo && v <= hi,
              "param %s default %g outside [%g, %g]", params_name(i), (double)v, (double)lo, (double)hi);
    }
}

int main(void)
{
    test_fmt();
    test_rx();
    test_send();
    test_numbers();
    test_params();
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
