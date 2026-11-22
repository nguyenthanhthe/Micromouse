/* Host unit test for the binary hub protocol (app/binlink.c): MODE tokens run
 * once and are acknowledged, downlink SEQ gaps are counted, the failsafe only
 * reports link loss, and the 20-byte uplink frame matches
 * desktop_hub/core/framing.py.
 *
 *   cd firmware
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Iapp -Ibsp -Icontrol -Idrivers
 *       tools/test_binlink.c -lm -o build/test_binlink
 *   build/test_binlink
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* binlink.c is compiled in here; skip the HAL-bound BSP header and provide
 * the few board functions it uses. */
#define BSP_H
static bool bsp_btn_mode_down(void) { return true; }

#include "control_task.h"
#include "itr1502.h"
#include "odometry.h"
#include "safety_guard.h"
#include "sensor_hub.h"

static uint16_t s_line_raw[2] = { 350U, 0U };
static bool s_line_tape[2] = { true, false };
static uint16_t s_line_thr = 1800U;
static bool s_line_armed = true;
static uint8_t s_sg_state;

uint16_t itr1502_raw(line_side_t side) { return s_line_raw[side == LINE_LEFT ? 0 : 1]; }
bool itr1502_on_tape(line_side_t side) { return s_line_tape[side == LINE_LEFT ? 0 : 1]; }
uint16_t itr1502_threshold(void) { return s_line_thr; }
bool safety_guard_line_armed(void) { return s_line_armed; }
uint8_t safety_guard_state(void) { return s_sg_state; }

static uint16_t s_tof[4] = { 123U, 2549U, 2550U, 0xFFFFU };
const uint16_t *sensor_hub_tof_ranges(void) { return s_tof; }
float sensor_hub_vbat(void) { return 7.4f; }
bool sensor_hub_tilt_deg(float *p, float *r) { *p = -12.3f; *r = 45.6f; return true; }
static int32_t s_enc_l, s_enc_r;
void control_task_get_enc_totals(int32_t *l, int32_t *r) { *l = s_enc_l; *r = s_enc_r; }
void odom_get(pose_t *out) { out->x = 0.0f; out->y = 0.0f; out->th = 3.1416f; }

static uint8_t s_tx[64];
static size_t s_tx_len;
void hm10_write(const char *data, size_t len)
{
    if (len <= sizeof s_tx) {
        memcpy(s_tx, data, len);
        s_tx_len = len;
    }
}

#include "../app/binlink.c"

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
static bool h_mode(uint8_t req, uint8_t arg) { s_mode_calls++; s_last_req = req; s_last_arg = arg; return s_accept; }
static void h_lost(void) { s_lost_calls++; }
static const binlink_hooks_t k_hooks = { h_drive, h_brake, h_speed, h_calib, h_pid, h_mode, h_lost };

static uint8_t s_seq;
static void send(uint8_t cmd, uint8_t sl, uint8_t sr, uint8_t flags, uint32_t now)
{
    uint8_t f[8] = { 0xAAU, 0x55U, cmd, sl, sr, flags, s_seq++, 0U };
    f[7] = binlink_crc8(&f[2], 5U);
    for (int i = 0; i < 8; i++) {
        (void)binlink_rx_byte(f[i], now);
    }
}

static void tlm(uint32_t now)
{
    s_tx_len = 0;
    s_tlm_last_ms = now - 1000U;             /* force a frame now */
    binlink_service(now, 0U);
}

static void line_tlm(uint32_t now)
{
    s_tx_len = 0;
    s_tlm_last_ms = now - 50U;               /* stagger window open, 20B frame not due */
    s_line_last_ms = now - 250U;
    binlink_service(now, 2U);
}

int main(void)
{
    uint32_t t = 1000U;

    binlink_init();
    binlink_set_hooks(&k_hooks);
    CHECK(!binlink_seen());

    /* CRC-8 poly 0x07 check value, same as framing.crc8. */
    CHECK(binlink_crc8((const uint8_t *)"123456789", 9U) == 0xF4U);

    /* A MODE token runs once; the retransmissions only keep the ACK. */
    send(BINLINK_CMD_MODE, BINLINK_MODE_RUN, 5U, 0U, t);
    send(BINLINK_CMD_MODE, BINLINK_MODE_RUN, 5U, 0U, t + 33U);
    send(BINLINK_CMD_MODE, BINLINK_MODE_RUN, 5U, 0U, t + 66U);
    CHECK(s_mode_calls == 1 && s_last_req == BINLINK_MODE_RUN);
    tlm(t + 70U);
    CHECK(s_tx_len == BINLINK_TLM_LEN);
    CHECK(s_tx[0] == 0x55U && s_tx[1] == 0xAAU);
    CHECK(s_tx[19] == binlink_crc8(&s_tx[2], 17U));
    CHECK(s_tx[17] == 5U);                   /* accepted */
    CHECK(s_tx[18] == 0U);                   /* nothing lost */
    CHECK((s_tx[13] & BINLINK_ST_BTN_SW3) != 0U);
    /* ToF cm: 12, 254, then >= 255 cm and "no target" both 0xFF. */
    CHECK(s_tx[8] == 12U && s_tx[9] == 254U && s_tx[10] == 0xFFU && s_tx[11] == 0xFFU);
    uint8_t ts0 = s_tx[16];
    tlm(t + 80U);
    CHECK(s_tx[16] == (uint8_t)(ts0 + 1U));  /* uplink counter */

    /* A refused request sets bit 7 of the ACK; the argument is passed on. */
    s_accept = false;
    send(BINLINK_CMD_MODE, BINLINK_MODE_RESUME, 6U, 3U, t + 100U);
    CHECK(s_mode_calls == 2 && s_last_arg == 3U);
    tlm(t + 110U);
    CHECK(s_tx[17] == (6U | BINLINK_ACK_REFUSED));
    s_accept = true;

    /* Token 0 is not a request. */
    send(BINLINK_CMD_MODE, BINLINK_MODE_ARM, 0U, 0U, t + 120U);
    CHECK(s_mode_calls == 2);

    /* Downlink loss: skip 3 SEQ numbers. */
    s_seq = (uint8_t)(s_seq + 3U);
    send(BINLINK_CMD_DRIVE, 0U, 0U, 0U, t + 150U);
    CHECK(binlink_rx_lost() == 3U);
    /* A corrupt frame is dropped, and the next good one counts it lost. */
    {
        uint8_t f[8] = { 0xAAU, 0x55U, BINLINK_CMD_DRIVE, 0U, 0U, 0U, s_seq++, 0x00U };
        f[7] = (uint8_t)(binlink_crc8(&f[2], 5U) ^ 0x01U);
        for (int i = 0; i < 8; i++) {
            (void)binlink_rx_byte(f[i], t + 160U);
        }
    }
    send(BINLINK_CMD_DRIVE, 0U, 0U, 0U, t + 170U);
    CHECK(binlink_rx_lost() == 4U);
    /* A hub restart (big SEQ jump) is not a loss. */
    s_seq = (uint8_t)(s_seq + 100U);
    send(BINLINK_CMD_DRIVE, 0U, 0U, 0U, t + 200U);
    CHECK(binlink_rx_lost() == 4U);

    /* E-STOP: BRAKE frames mark it active, it fades without them. */
    send(BINLINK_CMD_BRAKE, 0U, 0U, 0U, t + 300U);
    CHECK(s_brakes == 1 && binlink_estop_active(t + 300U));
    CHECK(!binlink_estop_active(t + 300U + BINLINK_ESTOP_HOLD_MS));

    /* Failsafe: silence reports link loss once and never brakes by itself. */
    binlink_service(t + 300U + BINLINK_FAILSAFE_MS + 1U, 2U);
    binlink_service(t + 300U + BINLINK_FAILSAFE_MS + 50U, 2U);
    CHECK(s_lost_calls == 1 && s_brakes == 1 && binlink_failsafe());
    send(BINLINK_CMD_DRIVE, 0U, 0U, 0U, t + 2000U);
    CHECK(!binlink_failsafe());

    /* Keys stay locked out after the session has gone quiet. */
    /* ponytail: measure silence after the t+2000 frame */
    CHECK(binlink_seen() && !binlink_active(t + 2000U + BINLINK_FAILSAFE_MS + 1000U));

    /* ASCII '$' at a frame boundary is handed to the text parser. */
    CHECK(!binlink_rx_byte('$', t + 2010U));

    /* Yaw is relative to the start heading: odometry at 180 deg reads +90.0. */
    tlm(t + 2150U);
    CHECK(s_tx[14] == 0x03U && s_tx[15] == 0x84U);

    /* 28 cm/s is 234 counts per frame: it used to wrap to -22 in an int8. */
    s_enc_l += 234; s_enc_r -= 234;
    tlm(t + 2200U);
    CHECK((int8_t)s_tx[6] == 58 && (int8_t)s_tx[7] == -58);
    /* The 2 counts that did not fit arrive with the next frame. */
    s_enc_l += 2; s_enc_r -= 2;
    tlm(t + 2300U);
    CHECK((int8_t)s_tx[6] == 1 && (int8_t)s_tx[7] == -1);
    /* A burst over the range saturates and is paid back, never wraps. */
    s_enc_l += 600; s_enc_r -= 600;
    tlm(t + 2400U);
    CHECK((int8_t)s_tx[6] == 127 && (int8_t)s_tx[7] == -127);
    tlm(t + 2500U);
    CHECK((int8_t)s_tx[6] == 23 && (int8_t)s_tx[7] == -23);

    /* Print one frame so framing.py can be checked against it. */
    tlm(t + 2100U);
    printf("frame:");
    for (size_t i = 0; i < s_tx_len; i++) {
        printf(" %02X", s_tx[i]);
    }
    printf("\n");

    /* 10-byte 55 AB line-sensor uplink frame (SENS1 only: L=350, R=0, THR=1800, LEFT_TAPE|GUARD_ARMED|RIGHT_OFF). */
    s_line_raw[0] = 350U; s_line_raw[1] = 0U;
    s_line_tape[0] = true; s_line_tape[1] = false;
    s_line_thr = 1800U; s_line_armed = true; s_sg_state = 0U;
    line_tlm(t + 2550U);
    CHECK(s_tx_len == BINLINK_LINE_LEN);
    CHECK(s_tx[0] == BINLINK_LINE_SYNC0 && s_tx[1] == BINLINK_LINE_SYNC1);
    CHECK(s_tx[9] == binlink_crc8(&s_tx[2], 7U));
    CHECK((((uint16_t)s_tx[2] << 8) | s_tx[3]) == 350U);
    CHECK((((uint16_t)s_tx[4] << 8) | s_tx[5]) == 0U);
    CHECK((((uint16_t)s_tx[6] << 8) | s_tx[7]) == 1800U);
    CHECK(s_tx[8] == (BINLINK_LINE_LEFT_TAPE | BINLINK_LINE_GUARD_ARMED | BINLINK_LINE_RIGHT_OFF));
    printf("line_frame:");
    for (size_t i = 0; i < s_tx_len; i++) {
        printf(" %02X", s_tx[i]);
    }
    printf("\n%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
