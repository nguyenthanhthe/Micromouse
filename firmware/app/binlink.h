/* Binary framing protocol over the BLE module on J10 (USART1, 9600 8N1).
 *
 * Downlink 8 bytes @<=30 Hz   [AA 55 | CMD SL SR FLAGS SEQ | CRC8]
 *   CRC8 poly 0x07 over the 5 bytes CMD..SEQ. SL/SR are int8 percent
 *   (-100..100). FLAGS: bit0 turbo, bit1 auto, bit2 reverse.
 *   CMD 0x01 DRIVE, 0x02 BRAKE, 0x03 SET_SPEED (SL = remote limit %),
 *   0x04 CALIB_IMU, 0x05 SET_PID (SL/SR/FLAGS = raw kp/ki/kd quantised),
 *   0x06 MODE (SL = BINLINK_MODE_*, SR = token 1..127, FLAGS = argument).
 *   SEQ counts every frame the hub sends; a gap is a lost downlink frame.
 *
 * MODE is the reliable channel for RUN/ARM/MANUAL/RESUME: the hub repeats the
 * same token until the uplink ACK echoes it. A repeated token is never run
 * twice, so a retransmission can not start a second run.
 *
 * Uplink 20 bytes @10 Hz      [55 AA | PH PH RL RL EL ER T0 T1 T2 T3 VB ST YW YW TS AK LO | CRC8]
 *   CRC8 over the 17 data bytes. Pitch/roll/yaw int16 in 0.1 deg (yaw wrapped
 *   to +-180, 0 = start heading), encoders int8 in BINLINK_ENC_SCALE counts per
 *   100 ms, ToF uint8 cm for all four
 *   sensors (0xFF = no target), VBAT uint8 0.1 V,
 *   STATUS: bit0 failsafe, bit1 link, bit2 auto, bit3 vbat low, bits4..6 FSM,
 *   bit7 SW3 held. TS = uplink frame counter (a gap is a lost uplink frame),
 *   AK = last MODE token handled (bit7 set: refused), LO = downlink frames
 *   lost so far (wrapping counter). 20 bytes = one HM-10 notification.
 *
 * Failsafe: no valid frame for BINLINK_FAILSAFE_MS -> hook link_lost() once
 * and the failsafe bit stays set until the next valid frame.
 *
 * The ASCII '$' protocol in link.c keeps working: a byte is offered here
 * first and only forwarded to the ASCII parser when no binary session is
 * active, so the two framings never steal each other's bytes.
 */
#ifndef BINLINK_H
#define BINLINK_H

#include <stdbool.h>
#include <stdint.h>

#define BINLINK_FRAME_LEN       8U
#define BINLINK_TLM_LEN         20U
#define BINLINK_LINE_LEN        10U
#define BINLINK_SYNC0           0xAAU
#define BINLINK_SYNC1           0x55U
#define BINLINK_LINE_SYNC0      0x55U
#define BINLINK_LINE_SYNC1      0xABU
#define BINLINK_ENC_SCALE       4     /* counts per EL/ER unit: +-127 reaches 60 cm/s, mirrored by framing.py */

/* Companion 10-byte line-sensor uplink flags: [55 AB | L_hi L_lo R_hi R_lo THR_hi THR_lo FLAGS | CRC8] */
#define BINLINK_LINE_LEFT_TAPE   0x01U
#define BINLINK_LINE_RIGHT_TAPE  0x02U
#define BINLINK_LINE_GUARD_ARMED 0x04U
#define BINLINK_LINE_GUARD_ACT   0x08U
#define BINLINK_LINE_RIGHT_OFF   0x10U

#define BINLINK_CMD_DRIVE       0x01U
#define BINLINK_CMD_BRAKE       0x02U
#define BINLINK_CMD_SET_SPEED   0x03U
#define BINLINK_CMD_CALIB_IMU   0x04U
#define BINLINK_CMD_SET_PID     0x05U
#define BINLINK_CMD_MODE        0x06U

/* MODE requests (SL byte of a MODE frame). */
#define BINLINK_MODE_RUN        1U    /* ARMED -> autonomous run */
#define BINLINK_MODE_ARM        2U    /* back to ARMED (not while running) */
#define BINLINK_MODE_MANUAL     3U    /* ARMED -> MANUAL */
#define BINLINK_MODE_RESUME     4U    /* RECOVERY -> resume, FLAGS = part line (0xFF = keep) */
#define BINLINK_MODE_CAL_GYRO   5U    /* ARMED: restart gyro bias, zero yaw */
#define BINLINK_ACK_REFUSED     0x80U /* uplink AK bit: the request was refused */
#define BINLINK_ESTOP_HOLD_MS   300U  /* a BRAKE frame this recent = hub E-STOP held */

#define BINLINK_FLAG_TURBO      0x01U
#define BINLINK_FLAG_AUTO       0x02U
#define BINLINK_FLAG_REV        0x04U

#define BINLINK_ST_FAILSAFE     0x01U
#define BINLINK_ST_LINK         0x02U
#define BINLINK_ST_AUTO         0x04U
#define BINLINK_ST_VBAT_LOW     0x08U
#define BINLINK_ST_BTN_SW3      0x80U

/* SET_PID quantisation, mirrored by desktop_hub/core/framing.py. */
#define BINLINK_PID_KP_SCALE    0.005f
#define BINLINK_PID_KI_SCALE    0.05f
#define BINLINK_PID_KD_SCALE    0.005f

typedef struct {
    void (*drive)(int8_t sl, int8_t sr, uint8_t flags);   /* percent, tank style */
    void (*brake)(void);                                  /* E-Stop / failsafe */
    void (*set_speed)(uint8_t percent);                   /* remote speed limit */
    void (*calib)(void);                                  /* IMU calibration */
    void (*set_pid)(uint8_t kp_raw, uint8_t ki_raw, uint8_t kd_raw);
    bool (*mode)(uint8_t req, uint8_t arg);               /* MODE request: true = accepted */
    void (*link_lost)(void);                              /* failsafe: hub went silent */
} binlink_hooks_t;

void binlink_init(void);
void binlink_reset(void);
void binlink_set_hooks(const binlink_hooks_t *hooks);

/* Feed one received byte. true: consumed by the binary protocol (in a frame,
 * a sync byte, or an ASCII-forbidden byte while a session is active). */
bool binlink_rx_byte(uint8_t c, uint32_t now_ms);

/* Main loop: runs the 500 ms failsafe and the 10 Hz telemetry. */
void binlink_service(uint32_t now_ms, uint8_t fsm_state);

bool binlink_active(uint32_t now_ms);   /* valid frame within the last second */
bool binlink_seen(void);                /* valid frame at any time since boot */
bool binlink_failsafe(void);
bool binlink_estop_active(uint32_t now_ms);   /* hub is streaming BRAKE (E-STOP latched) */
uint8_t binlink_rx_lost(void);                /* downlink frames lost (wrapping) */

/* CRC-8 poly 0x07 (shared with the ASCII-free test bench). */
uint8_t binlink_crc8(const uint8_t *data, uint32_t len);

#endif
