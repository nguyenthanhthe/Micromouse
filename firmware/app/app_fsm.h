/* Competition state machine.
 *
 *   ARMED ──START──▶ START_DELAY ──▶ RUN ──▶ FINISHED
 *     │ MODE                          │ button / pickup / blocked
 *     ▼                               ▼
 *   CALIBRATE (on site)            RECOVERY ──START──▶ START_DELAY
 *     │ MODE long (1.5 s)             │
 *     └── 2 s gyro + 2 s line ──▶ ARMED
 *
 * ARMED is where the robot sits before the run: it learns the gyro bias and
 * the floor brightness on its own, so the only touch needed is START.
 * Two buttons and one LED are enough for the whole competition:
 *   START  short  - start the run (300 ms delay, then go)
 *   MODE   short  - pick the part line the run starts from (the LED counts it)
 *   MODE   long   - calibrate on the spot (gyro bias, then the line threshold)
 *   any    button - emergency stop while running
 */
#ifndef APP_FSM_H
#define APP_FSM_H

void app_init(void);
void app_loop(void);

#endif
