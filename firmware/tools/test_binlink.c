/* Host unit test for the binary hub protocol (xe/bluetooth.c): MODE tokens run
 * once and are acknowledged, downlink SEQ gaps are counted, the failsafe only
 * reports link loss, and the 20-byte uplink frame matches
 * desktop_hub/core/framing.py.
 *
 * Build và chạy: python firmware/tools/chay_test_may_tinh.py test_binlink
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* xe/bluetooth.c (phần giao thức nhị phân với Hub) được biên dịch ngay trong
 * file này để test đọc được biến nội bộ của nó; các hàm của tầng khác mà nó
 * gọi được thay bằng bản giả ngay dưới đây. */
#include "xe.h"

bool chip_nut_che_do_dang_bam(void) { return true; }
void chip_cho_ms(uint32_t ms) { (void)ms; }
int chip_uart_lay_ky_tu(void) { return -1; }

static uint16_t s_tof[4] = { 123U, 2549U, 2550U, 0xFFFFU };
const uint16_t *cb_tof_khoang_cach(void) { return s_tof; }
float cb_pin(void) { return 7.4f; }
bool cb_nghieng_do(float *p, float *r) { *p = -12.3f; *r = 45.6f; return true; }
static int32_t s_enc_l, s_enc_r;
void dk_lay_tong_encoder(int32_t *l, int32_t *r) { *l = s_enc_l; *r = s_enc_r; }
void odo_lay(vi_tri_t *ra) { ra->x = 0.0f; ra->y = 0.0f; ra->th = 3.1416f; }

static uint8_t s_gui[64];
static size_t s_tx_len;
size_t chip_uart_ghi(const void *du_lieu, size_t do_dai)
{
    if (do_dai <= sizeof s_gui) {
        memcpy(s_gui, du_lieu, do_dai);
        s_tx_len = do_dai;
    }
    return do_dai;
}

#include "../xe/bluetooth.c"

static int s_fail, s_pass;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static int s_mode_calls, s_brakes, s_lost_calls;
static uint8_t s_last_req, s_last_arg;
static bool s_accept = true;

static void h_drive(int8_t a, int8_t b, uint8_t f) { (void)a; (void)b; (void)f; }
static void h_brake(void) { s_brakes++; }
static void h_speed(uint8_t p) { (void)p; }
static void h_calib(void) {}
static void h_pid(uint8_t a, uint8_t b, uint8_t c) { (void)a; (void)b; (void)c; }
static bool h_mode(uint8_t yeu_cau, uint8_t tham_so) { s_mode_calls++; s_last_req = yeu_cau; s_last_arg = tham_so; return s_accept; }
static void h_lost(void) { s_lost_calls++; }
static const hub_ham_xu_ly_t k_hooks = { h_drive, h_brake, h_speed, h_calib, h_pid, h_mode, h_lost };

static uint8_t s_seq;
static void send(uint8_t lenh, uint8_t sl, uint8_t sr, uint8_t co, uint32_t bay_gio)
{
    uint8_t f[8] = { 0xAAU, 0x55U, lenh, sl, sr, co, s_seq++, 0U };
    f[7] = hub_crc8(&f[2], 5U);
    for (int i = 0; i < 8; i++) {
        (void)hub_nhan_byte(f[i], bay_gio);
    }
}

static void tlm(uint32_t bay_gio)
{
    s_tx_len = 0;
    s_telemetry_cuoi_ms = bay_gio - 1000U;             /* force a frame now */
    hub_phuc_vu(bay_gio, 0U);
}

int main(void)
{
    uint32_t t = 1000U;

    hub_khoi_dong();
    hub_dat_ham_xu_ly(&k_hooks);
    CHECK(!hub_da_thay());

    /* CRC-8 poly 0x07 check value, same as framing.crc8. */
    CHECK(hub_crc8((const uint8_t *)"123456789", 9U) == 0xF4U);

    /* A MODE token runs once; the retransmissions only keep the ACK. */
    send(HUB_LENH_CHE_DO, HUB_CHE_DO_CHAY, 5U, 0U, t);
    send(HUB_LENH_CHE_DO, HUB_CHE_DO_CHAY, 5U, 0U, t + 33U);
    send(HUB_LENH_CHE_DO, HUB_CHE_DO_CHAY, 5U, 0U, t + 66U);
    CHECK(s_mode_calls == 1 && s_last_req == HUB_CHE_DO_CHAY);
    tlm(t + 70U);
    CHECK(s_tx_len == HUB_DO_DAI_TELEMETRY);
    CHECK(s_gui[0] == 0x55U && s_gui[1] == 0xAAU);
    CHECK(s_gui[19] == hub_crc8(&s_gui[2], 17U));
    CHECK(s_gui[17] == 5U);                   /* accepted */
    CHECK(s_gui[18] == 0U);                   /* nothing lost */
    CHECK((s_gui[13] & HUB_TT_NUT_SW3) != 0U);
    /* ToF cm: 12, 254, then >= 255 cm and "no target" both 0xFF. */
    CHECK(s_gui[8] == 12U && s_gui[9] == 254U && s_gui[10] == 0xFFU && s_gui[11] == 0xFFU);
    uint8_t ts0 = s_gui[16];
    tlm(t + 80U);
    CHECK(s_gui[16] == (uint8_t)(ts0 + 1U));  /* uplink counter */

    /* A refused request sets bit 7 of the ACK; the argument is passed on. */
    s_accept = false;
    send(HUB_LENH_CHE_DO, HUB_CHE_DO_CHAY_TIEP, 6U, 3U, t + 100U);
    CHECK(s_mode_calls == 2 && s_last_arg == 3U);
    tlm(t + 110U);
    CHECK(s_gui[17] == (6U | HUB_ACK_TU_CHOI));
    s_accept = true;

    /* Token 0 is not a request. */
    send(HUB_LENH_CHE_DO, HUB_CHE_DO_SAN_SANG, 0U, 0U, t + 120U);
    CHECK(s_mode_calls == 2);

    /* Downlink loss: skip 3 SEQ numbers. */
    s_seq = (uint8_t)(s_seq + 3U);
    send(HUB_LENH_LAI, 0U, 0U, 0U, t + 150U);
    CHECK(hub_so_khung_mat() == 3U);
    /* A corrupt frame is dropped, and the next good one counts it lost. */
    {
        uint8_t f[8] = { 0xAAU, 0x55U, HUB_LENH_LAI, 0U, 0U, 0U, s_seq++, 0x00U };
        f[7] = (uint8_t)(hub_crc8(&f[2], 5U) ^ 0x01U);
        for (int i = 0; i < 8; i++) {
            (void)hub_nhan_byte(f[i], t + 160U);
        }
    }
    send(HUB_LENH_LAI, 0U, 0U, 0U, t + 170U);
    CHECK(hub_so_khung_mat() == 4U);
    /* A hub restart (big SEQ jump) is not a loss. */
    s_seq = (uint8_t)(s_seq + 100U);
    send(HUB_LENH_LAI, 0U, 0U, 0U, t + 200U);
    CHECK(hub_so_khung_mat() == 4U);

    /* E-STOP: BRAKE frames mark it active, it fades without them. */
    send(HUB_LENH_PHANH, 0U, 0U, 0U, t + 300U);
    CHECK(s_brakes == 1 && hub_dang_dung_khan(t + 300U));
    CHECK(!hub_dang_dung_khan(t + 300U + HUB_GIU_DUNG_KHAN_MS));

    /* Failsafe: silence reports link loss once and never brakes by itself. */
    hub_phuc_vu(t + 300U + HUB_MAT_SONG_MS + 1U, 2U);
    hub_phuc_vu(t + 300U + HUB_MAT_SONG_MS + 50U, 2U);
    CHECK(s_lost_calls == 1 && s_brakes == 1 && hub_mat_song());
    send(HUB_LENH_LAI, 0U, 0U, 0U, t + 2000U);
    CHECK(!hub_mat_song());

    /* Keys stay locked out after the session has gone quiet. */
    /* ponytail: measure silence after the t+2000 frame */
    CHECK(hub_da_thay() && !hub_dang_noi(t + 2000U + HUB_MAT_SONG_MS + 1000U));

    /* ASCII '$' at a frame boundary is handed to the text parser. */
    CHECK(!hub_nhan_byte('$', t + 2010U));

    /* Yaw is relative to the start heading: odometry at 180 deg reads +90.0. */
    tlm(t + 2150U);
    CHECK(s_gui[14] == 0x03U && s_gui[15] == 0x84U);

    /* 28 cm/s is 234 counts per frame: it used to wrap to -22 in an int8. */
    s_enc_l += 234; s_enc_r -= 234;
    tlm(t + 2200U);
    CHECK((int8_t)s_gui[6] == 58 && (int8_t)s_gui[7] == -58);
    /* The 2 counts that did not fit arrive with the next frame. */
    s_enc_l += 2; s_enc_r -= 2;
    tlm(t + 2300U);
    CHECK((int8_t)s_gui[6] == 1 && (int8_t)s_gui[7] == -1);
    /* A burst over the range saturates and is paid back, never wraps. */
    s_enc_l += 600; s_enc_r -= 600;
    tlm(t + 2400U);
    CHECK((int8_t)s_gui[6] == 127 && (int8_t)s_gui[7] == -127);
    tlm(t + 2500U);
    CHECK((int8_t)s_gui[6] == 23 && (int8_t)s_gui[7] == -23);

    /* Print one frame so framing.py can be checked against it. */
    tlm(t + 2100U);
    printf("frame:");
    for (size_t i = 0; i < s_tx_len; i++) {
        printf(" %02X", s_gui[i]);
    }
    printf("\n%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
