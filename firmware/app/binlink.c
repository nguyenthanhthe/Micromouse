#include "binlink.h"

#include <math.h>

#include "bsp.h"
#include "control_task.h"
#include "hm10.h"
#include "itr1502.h"
#include "odometry.h"
#include "robot_config.h"
#include "safety_guard.h"
#include "sensor_hub.h"

#define BINLINK_TLM_PERIOD_MS   100U      /* 10 Hz uplink - nhe tai cho module BLE clone, khong tran FIFO */
#define BINLINK_LINE_PERIOD_MS  200U      /* 5 Hz companion line frame (staggered 50 ms after 20B tlm) */
#define BINLINK_SESSION_MS      1000U     /* keep the session while frames keep coming */
#define BINLINK_VBAT_LOW_V      VBAT_LOW_V

static const binlink_hooks_t *s_hooks;
static uint8_t s_buf[BINLINK_FRAME_LEN];
static uint8_t s_idx;
static uint32_t s_last_frame_ms;
static bool s_failsafe;
static int32_t s_enc_last_l, s_enc_last_r;
static uint32_t s_tlm_last_ms;
static uint32_t s_line_last_ms;     /* last 55 AB line-sensor uplink frame */
static uint32_t s_brake_ms;         /* last BRAKE frame (0 = none) */
static uint8_t s_tlm_seq;           /* uplink frame counter */
static uint8_t s_ack;               /* last MODE token handled, bit7 = refused */
static uint8_t s_rx_seq;            /* SEQ of the last valid downlink frame */
static bool s_rx_seq_ok;            /* s_rx_seq is meaningful (session alive) */
static bool s_seen;                 /* a valid frame arrived since boot */
static uint8_t s_rx_lost;           /* downlink frames lost, wrapping */

#define BINLINK_SEQ_RESYNC 64U      /* a bigger jump is a hub restart, not a loss */

uint8_t binlink_crc8(const uint8_t *data, uint32_t len)
{
    uint8_t crc = 0;

    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t k = 0; k < 8U; k++) {
            if (crc & 0x80U) {
                crc = (uint8_t)(((crc << 1) ^ 0x07U) & 0xFFU);
            } else {
                crc = (uint8_t)((crc << 1) & 0xFFU);
            }
        }
    }
    return crc;
}

void binlink_init(void)
{
    binlink_reset();
}

void binlink_reset(void)
{
    s_idx = 0;
    s_last_frame_ms = 0;
    s_failsafe = false;
    s_brake_ms = 0;
    s_rx_seq_ok = false;
    s_line_last_ms = 0;
    control_task_get_enc_totals(&s_enc_last_l, &s_enc_last_r);
}

void binlink_set_hooks(const binlink_hooks_t *hooks) { s_hooks = hooks; }

bool binlink_active(uint32_t now_ms)
{
    return s_last_frame_ms != 0U && now_ms - s_last_frame_ms <= BINLINK_SESSION_MS;
}

bool binlink_seen(void) { return s_seen; }

bool binlink_failsafe(void) { return s_failsafe; }

bool binlink_estop_active(uint32_t now_ms)
{
    return s_brake_ms != 0U && now_ms - s_brake_ms < BINLINK_ESTOP_HOLD_MS;
}

uint8_t binlink_rx_lost(void) { return s_rx_lost; }

/* MODE: run each token once; a retransmission only refreshes the ACK. */
static void handle_mode(uint8_t req, uint8_t token, uint8_t arg)
{
    token &= 0x7FU;
    if (token == 0U || token == (s_ack & 0x7FU) || s_hooks == NULL || s_hooks->mode == NULL) {
        return;
    }
    s_ack = s_hooks->mode(req, arg) ? token : (uint8_t)(token | BINLINK_ACK_REFUSED);
}

static void handle_frame(uint32_t now_ms)
{
    const uint8_t cmd = s_buf[2];
    const int8_t sl = (int8_t)s_buf[3];
    const int8_t sr = (int8_t)s_buf[4];
    const uint8_t flags = s_buf[5];
    const uint8_t seq = s_buf[6];

    /* A jump of BINLINK_SEQ_RESYNC or more (about 2 s at 30 Hz) is a hub
     * restart with a fresh SEQ, not a loss. */
    if (s_rx_seq_ok) {
        uint8_t gap = (uint8_t)(seq - s_rx_seq - 1U);
        if (gap < BINLINK_SEQ_RESYNC) {
            s_rx_lost = (uint8_t)(s_rx_lost + gap);
        }
    }
    s_rx_seq = seq;
    s_rx_seq_ok = true;
    s_last_frame_ms = now_ms;
    s_seen = true;
    if (cmd == BINLINK_CMD_BRAKE) {
        s_brake_ms = now_ms != 0U ? now_ms : 1U;
    }
    if (s_failsafe) {
        s_failsafe = false;           /* a valid frame revives the link */
    }
    if (s_hooks == NULL) {
        return;
    }
    switch (cmd) {
    case BINLINK_CMD_DRIVE:     s_hooks->drive(sl, sr, flags); break;
    case BINLINK_CMD_BRAKE:     s_hooks->brake(); break;
    case BINLINK_CMD_SET_SPEED: s_hooks->set_speed((uint8_t)sl); break;
    case BINLINK_CMD_CALIB_IMU: s_hooks->calib(); break;
    case BINLINK_CMD_SET_PID:   s_hooks->set_pid((uint8_t)sl, (uint8_t)sr, flags); break;
    case BINLINK_CMD_MODE:      handle_mode((uint8_t)sl, (uint8_t)sr, flags); break;
    default:
        break;                        /* unknown CMD: frame counted, ignored */
    }
}

bool binlink_rx_byte(uint8_t c, uint32_t now_ms)
{
    if (s_idx == 0U) {
        if (c == '$') {
            /* An ASCII '$' command steals the line: the hub keeps the binary
             * heartbeat flowing, so a strict "binary owns everything" rule
             * would make $RUN/$STOP unreachable while the hub is connected.
             * Heartbeat frames resume the session on the next sync pair and
             * are swallowed here, never reaching the ASCII parser. */
            return false;
        }
        if (c != BINLINK_SYNC0) {
            return false;             /* plain ASCII / manual-drive byte */
        }
        s_buf[0] = c;
        s_idx = 1U;
        return true;
    }
    if (s_idx == 1U) {
        if (c == BINLINK_SYNC1) {
            s_buf[1] = c;
            s_idx = 2U;
            return true;
        }
        s_idx = (c == BINLINK_SYNC0) ? 1U : 0U;   /* AA AA ... or noise */
        if (s_idx == 1U) {
            s_buf[0] = c;
        }
        return true;
    }
    s_buf[s_idx++] = c;
    if (s_idx < BINLINK_FRAME_LEN) {
        return true;
    }
    s_idx = 0;
    if (binlink_crc8(&s_buf[2], 5U) != s_buf[7]) {
        return true;                  /* corrupt frame: consumed and dropped */
    }
    handle_frame(now_ms);
    return true;
}

/* Counts since the last frame, in EL/ER units. What the byte can not carry
 * (the fraction, or a burst over the range) stays for the next frame, so the
 * sum of the bytes never drifts from the wheel total. */
static int8_t enc_step(int32_t total, int32_t *last)
{
    int32_t d = (total - *last) / BINLINK_ENC_SCALE;

    if (d > 127) {
        d = 127;
    } else if (d < -127) {
        d = -127;
    }
    *last += d * BINLINK_ENC_SCALE;
    return (int8_t)d;
}

static void push_tlm(uint32_t now_ms, uint8_t fsm_state)
{
    const uint16_t *tof = sensor_hub_tof_ranges();
    float pitch_deg = 0.0f, roll_deg = 0.0f;
    int32_t enc_l, enc_r;
    uint8_t frame[BINLINK_TLM_LEN];
    int16_t ph = 0, rl = 0, yw = 0;
    int8_t el = 0, er = 0;
    uint8_t status = BINLINK_ST_LINK;
    float vbat;

    sensor_hub_tilt_deg(&pitch_deg, &roll_deg);
    ph = (int16_t)lroundf(pitch_deg * 10.0f);
    rl = (int16_t)lroundf(roll_deg * 10.0f);
    /* Real heading: odometry fuses the MPU-6050 gyro when it is healthy. */
    pose_t odom;
    odom_get(&odom);
    float yaw_deg = (odom.th - START_HEADING_RAD) * 57.29578f;   /* 0 = start heading, + = left */
    while (yaw_deg > 180.0f) {
        yaw_deg -= 360.0f;
    }
    while (yaw_deg <= -180.0f) {
        yaw_deg += 360.0f;
    }
    yw = (int16_t)lroundf(yaw_deg * 10.0f);

    control_task_get_enc_totals(&enc_l, &enc_r);
    el = enc_step(enc_l, &s_enc_last_l);
    er = enc_step(enc_r, &s_enc_last_r);

    vbat = sensor_hub_vbat();
    if (vbat < BINLINK_VBAT_LOW_V) {
        status |= BINLINK_ST_VBAT_LOW;
    }
    if (s_failsafe) {
        status |= BINLINK_ST_FAILSAFE;
    }
    if (fsm_state == 2U) {            /* ST_RUN */
        status |= BINLINK_ST_AUTO;
    }
    if (bsp_btn_mode_down()) {
        status |= BINLINK_ST_BTN_SW3;
    }
    status |= (uint8_t)((fsm_state & 0x07U) << 4);

    frame[0] = 0x55U;
    frame[1] = 0xAAU;
    frame[2] = (uint8_t)(ph >> 8);
    frame[3] = (uint8_t)(ph & 0xFFU);
    frame[4] = (uint8_t)(rl >> 8);
    frame[5] = (uint8_t)(rl & 0xFFU);
    frame[6] = (uint8_t)el;
    frame[7] = (uint8_t)er;
    /* ToF cm, all four sensors: 0xFFFF (no target) and everything >= 255 cm
     * collapses to 0xFF. Order follows XSHUT_1..4: Diag-L +40, Front-L +10,
     * Front-R -10, Diag-R -40 deg. */
    for (int i = 0; i < 4; i++) {
        frame[8 + i] = tof[i] >= 2550U ? 0xFFU : (uint8_t)(tof[i] / 10U);
    }
    frame[12] = (uint8_t)lroundf(vbat * 10.0f);
    frame[13] = status;
    frame[14] = (uint8_t)(yw >> 8);
    frame[15] = (uint8_t)(yw & 0xFFU);
    frame[16] = s_tlm_seq++;
    frame[17] = s_ack;
    frame[18] = s_rx_lost;
    frame[19] = binlink_crc8(&frame[2], 17U);
    (void)now_ms;
    hm10_write((const char *)frame, BINLINK_TLM_LEN);
}

static void push_line_tlm(void)
{
    uint16_t l = itr1502_raw(LINE_LEFT);
    uint16_t r = itr1502_raw(LINE_RIGHT);
    uint16_t thr = itr1502_threshold();
    uint8_t flags = 0U;
    uint8_t frame[BINLINK_LINE_LEN];
    uint8_t sg = safety_guard_state();

    if (itr1502_on_tape(LINE_LEFT)) {
        flags |= BINLINK_LINE_LEFT_TAPE;
    }
    if (itr1502_on_tape(LINE_RIGHT)) {
        flags |= BINLINK_LINE_RIGHT_TAPE;
    }
    if (safety_guard_line_armed()) {
        flags |= BINLINK_LINE_GUARD_ARMED;
    }
    if (sg >= 1U && sg <= 5U) {
        flags |= BINLINK_LINE_GUARD_ACT;
    }
    if (!LINE_RIGHT_ENABLE) {
        flags |= BINLINK_LINE_RIGHT_OFF;
    }

    frame[0] = BINLINK_LINE_SYNC0;
    frame[1] = BINLINK_LINE_SYNC1;
    frame[2] = (uint8_t)(l >> 8);
    frame[3] = (uint8_t)(l & 0xFFU);
    frame[4] = (uint8_t)(r >> 8);
    frame[5] = (uint8_t)(r & 0xFFU);
    frame[6] = (uint8_t)(thr >> 8);
    frame[7] = (uint8_t)(thr & 0xFFU);
    frame[8] = flags;
    frame[9] = binlink_crc8(&frame[2], 7U);
    hm10_write((const char *)frame, BINLINK_LINE_LEN);
}

void binlink_service(uint32_t now_ms, uint8_t fsm_state)
{
    /* Failsafe: the laptop went silent -> tell the app once (it stops MANUAL). */
    if (!s_failsafe && s_last_frame_ms != 0U &&
        now_ms - s_last_frame_ms > BINLINK_FAILSAFE_MS) {
        s_failsafe = true;
        if (s_hooks != NULL && s_hooks->link_lost != NULL) {
            s_hooks->link_lost();
        }
    }

    /* ponytail: stream 10 Hz telemetry continuously; stagger 5 Hz line frame so TX never bursts */
    if (now_ms - s_tlm_last_ms >= BINLINK_TLM_PERIOD_MS) {
        s_tlm_last_ms = now_ms;
        push_tlm(now_ms, fsm_state);
    } else if (now_ms - s_line_last_ms >= BINLINK_LINE_PERIOD_MS &&
               now_ms - s_tlm_last_ms >= 50U) {
        s_line_last_ms = now_ms;
        push_line_tlm();
    }
}
