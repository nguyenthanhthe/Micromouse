/* Hard safety reflexes that override the trajectory tracker.
 *
 *  - Tape: the ADC watchdog interrupt brakes the motors the moment a line
 *    sensor crosses the tape threshold. The 1 kHz tick confirms it, then backs
 *    off and pivots the nose inward, away from the tape.
 *  - Cube: a ToF reading that is too close - or close and not on the map -
 *    halts the robot; if the way stays blocked it backs off and retries a
 *    limited number of times.
 */
#ifndef SAFETY_GUARD_H
#define SAFETY_GUARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GUARD_CMD_NONE = 0,     /* tracker is in control */
    GUARD_CMD_BRAKE,
    GUARD_CMD_VELOCITY,     /* drive the wheels at the returned speeds */
} guard_cmd_t;

void safety_guard_init(void);
void safety_guard_arm(bool line, bool tof);
void safety_guard_reset(void);                 /* clear state and counters */

void safety_guard_line_irq(void);              /* ADC watchdog ISR */
void safety_guard_tick_1khz(bool left_on_tape, bool right_on_tape);
bool safety_guard_brake_pending(void);         /* an unconfirmed tape hit is being held */
guard_cmd_t safety_guard_command(float *v_left, float *v_right);

/* Latest ranges from the main loop (0xFFFF = no target / sensor absent). */
/* Diagonal halt distance in place of TOF_HALT_MM, 0 = back to TOF_HALT_MM. */
void safety_guard_set_diag_halt(uint16_t mm);
void safety_guard_tof_update(const uint16_t range_mm[], uint8_t count);
/* The caller knows the map: mark a sensor whose return is close and not
 * explained by a static cube. Call it before safety_guard_tof_update(). */
void safety_guard_tof_unknown(uint8_t sensor, bool close);

bool     safety_guard_active(void);
bool     safety_guard_line_armed(void);
uint16_t safety_guard_line_events(void);
uint16_t safety_guard_tof_events(void);
bool     safety_guard_tof_gave_up(void);       /* blocked after all retries */
bool     safety_guard_line_gave_up(void);      /* tape retries exceeded */
uint8_t  safety_guard_state(void);             /* internal state, for telemetry only */

#endif
