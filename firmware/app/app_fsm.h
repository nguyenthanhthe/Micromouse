/* Competition state machine.
 *
 *   ARMED ──START──▶ START_DELAY ──▶ RUN ──▶ FINISHED
 *     │ MODE                          │ button / pickup / blocked
 *     ▼                               ▼
 *   MANUAL (Run 1, Bluetooth)      RECOVERY ──START──▶ START_DELAY
 *
 * ARMED is where the robot sits during the 30 s lock: it learns the gyro bias
 * and the floor brightness on its own, so the only touch needed is START.
 */
#ifndef APP_FSM_H
#define APP_FSM_H

void app_init(void);
void app_loop(void);

#endif
