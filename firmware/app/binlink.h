/* Binary framing protocol over the BLE module on J10 (USART1, 115200 8N1).
 *
 * Downlink 8 bytes @<=30 Hz   [AA 55 | CMD SL SR FLAGS SEQ | CRC8]
 *   CRC8 poly 0x07 over the 5 bytes CMD..SEQ. SL/SR are int8 percent
 *   (-100..100). FLAGS: bit0 turbo, bit1 auto, bit2 reverse.
 *   CMD 0x01 DRIVE, 0x02 BRAKE, 0x03 SET_SPEED (SL = remote limit %),
 *   0x04 CALIB_IMU, 0x05 SET_PID (SL/SR/FLAGS = raw kp/ki/kd quantised).
 *
 * Uplink 17 bytes @50 Hz      [55 AA | PH PH RL RL EL ER T0 T1 T2 T3 VB ST YW YW | CRC8]
 *   CRC8 over the 14 data bytes. Pitch/roll/yaw int16 in 0.1 deg (yaw wrapped
 *   to +-180), encoders int8 counts per 50 ms, ToF uint8 cm for all four
 *   sensors (0xFF = no target), VBAT uint8 0.1 V,
 *   STATUS: bit0 failsafe, bit1 link, bit2 auto, bit3 vbat low, bits4..6 FSM.
 *
 * Failsafe: no valid frame for BINLINK_FAILSAFE_MS -> hook_brake() once and
 * the failsafe bit stays set until the next valid frame.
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
#define BINLINK_TLM_LEN         17U
#define BINLINK_SYNC0           0xAAU
#define BINLINK_SYNC1           0x55U

#define BINLINK_CMD_DRIVE       0x01U
#define BINLINK_CMD_BRAKE       0x02U
#define BINLINK_CMD_SET_SPEED   0x03U
#define BINLINK_CMD_CALIB_IMU   0x04U
#define BINLINK_CMD_SET_PID     0x05U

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
} binlink_hooks_t;

void binlink_init(void);
void binlink_reset(void);
void binlink_set_hooks(const binlink_hooks_t *hooks);

/* Feed one received byte. true: consumed by the binary protocol (in a frame,
 * a sync byte, or an ASCII-forbidden byte while a session is active). */
bool binlink_rx_byte(uint8_t c, uint32_t now_ms);

/* Main loop: runs the 500 ms failsafe and the 50 Hz telemetry. */
void binlink_service(uint32_t now_ms, uint8_t fsm_state);

bool binlink_active(uint32_t now_ms);   /* valid frame within the last second */
bool binlink_failsafe(void);

/* CRC-8 poly 0x07 (shared with the ASCII-free test bench). */
uint8_t binlink_crc8(const uint8_t *data, uint32_t len);

#endif
