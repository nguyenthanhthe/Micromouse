/* Host unit test for the ground-station link: in_chuoi, lệnh chữ và tham số
 * (xe/bluetooth.c, xe/dieu_khien_banh_xe.c), compiled for the PC exactly as
 * they run on the robot (no hardware needed: kiem_thu/gia_lap_phan_cung.c).
 * Checksum vectors were computed independently in Python (tools/mm_link.py).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_link
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "xe.h"

static int s_fail, s_pass;
static char s_gui[512];
static size_t s_tx_len;

/* UART giả (kiem_thu/gia_lap_phan_cung.c): bắt lại những gì lenh_chu_gui() gửi đi. */
extern size_t (*gia_lap_uart_ghi)(const void *du_lieu, size_t do_dai);
static size_t bat_uart(const void *du_lieu, size_t do_dai)
{
    if (s_tx_len + do_dai < sizeof s_gui) {
        memcpy(s_gui + s_tx_len, du_lieu, do_dai);
        s_tx_len += do_dai;
        s_gui[s_tx_len] = '\0';
    }
    return do_dai;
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
    char da_lay[64];
    va_list ap;

    va_start(ap, f);
    in_chuoi_v(da_lay, sizeof da_lay, f, ap);
    va_end(ap);
    CHECK(strcmp(da_lay, want) == 0, "fmt \"%s\": got \"%s\", want \"%s\"", f, da_lay, want);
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
    check_fmt("12.5s", "%lu.%lus", 12UL, 5UL);    /* may_trang_thai.c prints tenths this way */

    int n = in_chuoi(small, sizeof small, "%s", "abcdefgh");
    CHECK(n == 8 && strcmp(small, "abcde") == 0, "truncation: n=%d buf=\"%s\"", n, small);
}

/* Feed a whole string; return the result of the last byte. */
static lenh_chu_nhan_t feed(const char *s, uint32_t bay_gio, lenh_chu_t *lenh)
{
    lenh_chu_nhan_t r = LENH_CHU_CHUYEN_TIEP;

    for (; *s != '\0'; s++) {
        r = lenh_chu_nhan_byte((uint8_t)*s, bay_gio, lenh);
    }
    return r;
}

static void test_rx(void)
{
    lenh_chu_t c;

    lenh_chu_dat_lai();
    CHECK(lenh_chu_tong_kiem("PING", 4) == 0x10, "checksum PING");
    CHECK(lenh_chu_tong_kiem("SET,KP,0.05", 11) == 0x42, "checksum SET");

    CHECK(lenh_chu_nhan_byte('W', 0, &c) == LENH_CHU_CHUYEN_TIEP, "drive key passes through");

    CHECK(feed("$PING*10\n", 0, &c) == LENH_CHU_DU_DONG, "ping line");
    CHECK(c.so_tham_so == 1 && strcmp(c.ds_tham_so[0], "PING") == 0 && c.co_tong_kiem && c.dung_tong_kiem, "ping parsed");

    /* The checksum covers the bytes as sent: lower-case "set" flips bit 0x20
     * three times, so 0x42 becomes 0x62. */
    CHECK(feed("$set,KP,0.05*62\r", 0, &c) == LENH_CHU_DU_DONG, "set line, CR terminated");
    CHECK(c.so_tham_so == 3 && strcmp(c.ds_tham_so[0], "SET") == 0 && strcmp(c.ds_tham_so[1], "KP") == 0 &&
          strcmp(c.ds_tham_so[2], "0.05") == 0 && c.dung_tong_kiem, "set parsed, command upper-cased");
    feed("$set,KP,0.05*42\n", 0, &c);
    CHECK(!c.dung_tong_kiem, "checksum of the upper-cased text is not accepted for lower-case input");

    feed("$PING*11\n", 0, &c);
    CHECK(c.co_tong_kiem && !c.dung_tong_kiem, "wrong checksum rejected");
    feed("$PING*1\n", 0, &c);
    CHECK(c.co_tong_kiem && !c.dung_tong_kiem, "one hex digit rejected");
    feed("$PING*10X\n", 0, &c);
    CHECK(c.co_tong_kiem && !c.dung_tong_kiem, "trailing garbage rejected");
    feed("$PING*1g\n", 0, &c);
    CHECK(c.co_tong_kiem && !c.dung_tong_kiem, "non-hex rejected");
    feed("$STOP\n", 0, &c);
    CHECK(c.so_tham_so == 1 && !c.co_tong_kiem, "missing checksum flagged");
    feed("$GET*56\n", 0, &c);
    CHECK(c.dung_tong_kiem, "GET");
    feed("$tlm,50*5c\n", 0, &c);
    CHECK(c.dung_tong_kiem && strcmp(c.ds_tham_so[1], "50") == 0, "lower-case hex digits accepted");

    /* A new '$' restarts the line: the garbage before it is discarded. */
    CHECK(feed("$GARB$PING*10\n", 0, &c) == LENH_CHU_DU_DONG && c.dung_tong_kiem && strcmp(c.ds_tham_so[0], "PING") == 0,
          "restart on '$'");

    /* A stray '$' must not swallow drive keys forever. */
    lenh_chu_dat_lai();
    lenh_chu_nhan_byte('$', 0, &c);
    CHECK(lenh_chu_nhan_byte('W', 10, &c) == LENH_CHU_DANG_NHAN, "inside a line: consumed");
    CHECK(lenh_chu_nhan_byte('W', 10 + LENH_CHU_DONG_HET_GIO_MS + 1, &c) == LENH_CHU_CHUYEN_TIEP, "timed-out line releases keys");

    /* Over-long lines come back as malformed, not truncated commands. */
    char longline[LENH_CHU_DONG_TOI_DA + 20];
    memset(longline, 'A', sizeof longline);
    longline[0] = '$';
    longline[sizeof longline - 2] = '\n';
    longline[sizeof longline - 1] = '\0';
    CHECK(feed(longline, 0, &c) == LENH_CHU_DU_DONG && c.so_tham_so == 0, "overflow -> argc 0");

    feed("$\n", 0, &c);
    CHECK(c.so_tham_so == 0, "empty line -> argc 0");

    feed("$A,B,C,D,E,F,G,H*00\n", 0, &c);
    CHECK(c.so_tham_so == LENH_CHU_SO_THAM_SO_TOI_DA, "argument count capped (%u)", c.so_tham_so);
}

static void test_send(void)
{
    s_tx_len = 0;
    lenh_chu_gui("ACK,PING,%lu", 1234UL);
    CHECK(strcmp(s_gui, "$ACK,PING,1234*5D\n") == 0, "framing: got \"%s\"", s_gui);

    s_tx_len = 0;
    lenh_chu_gui("T,%d,%d,%d", 1, 2, 3);
    CHECK(strcmp(s_gui, "$T,1,2,3*48\n") == 0, "framing T: got \"%s\"", s_gui);

    /* Round trip: what the robot sends, the robot's own parser accepts. */
    lenh_chu_t c;
    lenh_chu_dat_lai();
    CHECK(feed(s_gui, 0, &c) == LENH_CHU_DU_DONG && c.dung_tong_kiem && c.so_tham_so == 4, "round trip");

    /* Oversized bodies are truncated but still framed with a valid checksum. */
    char big[200];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    s_tx_len = 0;
    lenh_chu_gui("%s", big);
    size_t n = strlen(s_gui);
    CHECK(n == 1 + 120 + 4 && s_gui[n - 1] == '\n' && s_gui[n - 4] == '*', "truncated frame (len %zu)", n);
}

static void test_numbers(void)
{
    float v;
    uint32_t u;
    char bo_dem[24];

    CHECK(lenh_chu_doc_so_thuc("0.045", &v) && fabsf(v - 0.045f) < 1e-7f, "0.045");
    CHECK(lenh_chu_doc_so_thuc("-1.5", &v) && v == -1.5f, "-1.5");
    CHECK(lenh_chu_doc_so_thuc("+28", &v) && v == 28.0f, "+28");
    CHECK(lenh_chu_doc_so_thuc(".5", &v) && v == 0.5f, ".5");
    CHECK(lenh_chu_doc_so_thuc("3.", &v) && v == 3.0f, "3.");
    CHECK(lenh_chu_doc_so_thuc("0.0645000001", &v) && fabsf(v - 0.0645f) < 1e-6f, "extra decimals ignored");
    CHECK(!lenh_chu_doc_so_thuc("", &v), "empty");
    CHECK(!lenh_chu_doc_so_thuc("-", &v), "sign only");
    CHECK(!lenh_chu_doc_so_thuc(".", &v), "dot only");
    CHECK(!lenh_chu_doc_so_thuc("1e3", &v), "exponent rejected");
    CHECK(!lenh_chu_doc_so_thuc("1.2.3", &v), "two dots");
    CHECK(!lenh_chu_doc_so_thuc("nan", &v), "nan");
    CHECK(!lenh_chu_doc_so_thuc("99999999999", &v), "huge");

    CHECK(lenh_chu_doc_so_nguyen("100", &u) && u == 100U, "uint 100");
    CHECK(!lenh_chu_doc_so_nguyen("-1", &u) && !lenh_chu_doc_so_nguyen("", &u) && !lenh_chu_doc_so_nguyen("12a", &u), "uint junk");
    CHECK(!lenh_chu_doc_so_nguyen("99999999999", &u), "uint overflow");

    lenh_chu_in_so_thuc(bo_dem, sizeof bo_dem, 0.045f);
    CHECK(strcmp(bo_dem, "0.04500") == 0, "format 0.045 -> %s", bo_dem);
    lenh_chu_in_so_thuc(bo_dem, sizeof bo_dem, -1.25f);
    CHECK(strcmp(bo_dem, "-1.25000") == 0, "format -1.25 -> %s", bo_dem);
    lenh_chu_in_so_thuc(bo_dem, sizeof bo_dem, 28.0f);
    CHECK(strcmp(bo_dem, "28.00000") == 0, "format 28 -> %s", bo_dem);
    lenh_chu_in_so_thuc(bo_dem, sizeof bo_dem, 0.0645f);
    CHECK(strcmp(bo_dem, "0.06450") == 0, "format 0.0645 -> %s", bo_dem);
}

static void test_params(void)
{
    float v, lo, hi;

    tham_so_mac_dinh();
    CHECK(tham_so_doc("kp", &v) && v == 0.045f, "default KP, case-insensitive");
    CHECK(tham_so_dat("KP", 0.06f) && tham_so_xe()->pid_kp == 0.06f, "set KP");
    CHECK(!tham_so_dat("KP", -0.1f) && tham_so_xe()->pid_kp == 0.06f, "below range rejected, value kept");
    CHECK(!tham_so_dat("KP", 5.0f), "above range rejected");
    CHECK(!tham_so_dat("KP", NAN), "NaN rejected");
    CHECK(!tham_so_dat("NOPE", 1.0f) && !tham_so_doc("NOPE", &v), "unknown name");
    CHECK(tham_so_khoang("CRUISE", &lo, &hi) && lo == 0.0f && hi == 80.0f, "range lookup");
    tham_so_mac_dinh();
    CHECK(tham_so_xe()->pid_kp == 0.045f, "reset restores defaults");

    /* Every table entry must be reachable by name and start inside its range. */
    for (uint8_t i = 0; i < tham_so_so_luong(); i++) {
        CHECK(tham_so_doc(tham_so_ten(i), &v) && tham_so_khoang(tham_so_ten(i), &lo, &hi) && v >= lo && v <= hi,
              "param %s default %g outside [%g, %g]", tham_so_ten(i), (double)v, (double)lo, (double)hi);
    }
}

int main(void)
{
    gia_lap_uart_ghi = bat_uart;
    test_fmt();
    test_rx();
    test_send();
    test_numbers();
    test_params();
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
