/* Robot, sensor and strategy constants - the one file to edit when tuning.
 *
 * MEASURE = must be measured on the real robot before trusting the run.
 * TUNE    = a sane starting point, expected to change on the bench.
 * Units: cm, s, rad unless the name says otherwise.
 */
#ifndef ROBOT_CONFIG_H
#define ROBOT_CONFIG_H

/* ---- Drive train (sim/params.py) -------------------------------------- */
#define WHEEL_RADIUS_CM          1.6f
#define WHEEL_TRACK_CM           7.2f
#define ENC_COUNTS_PER_WHEEL_REV 1400.0f   /* MEASURE: 7 PPR x4 x gear 1:50 */
#define CM_PER_COUNT             (6.2831853f * WHEEL_RADIUS_CM / ENC_COUNTS_PER_WHEEL_REV)

/* MEASURE: +1/-1 so that "forward" drives both wheels forward and both
 * encoders count up. Check with the bench commands in MANUAL mode. */
#define MOTOR_LEFT_SIGN          (+1)
#define MOTOR_RIGHT_SIGN         (+1)
#define ENC_LEFT_SIGN            (+1)
#define ENC_RIGHT_SIGN           (-1)
#define IMU_GYRO_Z_SIGN          (+1)      /* +1 when a left (CCW) turn reads positive */

/* ---- Wheel speed loop (200 Hz) ---------------------------------------- */
#define PID_KV_V_PER_CMS         0.12f     /* TUNE: feed-forward, volts per cm/s */
#define PID_KS_V                 0.45f     /* TUNE: static friction, volts */
#define PID_KP_V_PER_CMS         0.08f     /* TUNE */
#define PID_KI_V_PER_CM          0.90f     /* TUNE */
#define PID_MAX_VOLTS            6.0f      /* never ask the N20 for more than this */
#define VBAT_NOMINAL_V           7.4f
#define VBAT_DIVIDER             4.03f     /* (100k + 33k) / 33k */
#define VBAT_DIODE_DROP_V        0.45f     /* Schottky D1 ahead of the divider */
#define VBAT_LOW_V               6.6f

/* ---- Trajectory tracking ---------------------------------------------- */
#define CRUISE_SPEED_CMS         28.0f     /* safe cruise: clean run beats speed */
#define MIN_SPEED_CMS            6.0f
#define ACCEL_CMS2               60.0f
#define DECEL_CMS2               80.0f
#define OMEGA_MAX_RADS           3.0f
#define LOOKAHEAD_CM             10.0f
#define PIVOT_HEADING_ERR_RAD    1.05f     /* beyond this, turn in place first */
#define PIVOT_OMEGA_RADS         2.0f

/* ---- Line sensors (TCRT5000 on ADC1) ----------------------------------
 * 1: emitter follower, white floor reads HIGH and black tape LOW.
 * 0: the opposite (docs/GPIO_MAP.md section 3 describes it this way).
 * MEASURE on the real floor - the two project documents disagree. */
#define LINE_TAPE_IS_LOW         1
#define LINE_DEFAULT_THRESHOLD   1800      /* used until the floor is calibrated */
#define LINE_CONFIRM_SAMPLES     3         /* consecutive 1 kHz samples */
#define LINE_GUARD_OFF_START_CM  25.0f     /* guard off while crossing the start line */
#define LINE_GUARD_OFF_END_CM    32.0f     /* ... and the finish line */

/* ---- ToF array --------------------------------------------------------
 * Order follows XSHUT_1..4. Mount pose is relative to the axle centre:
 * x forward, y left, angle CCW from straight ahead.  MEASURE all of these. */
#define TOF_COUNT                4
#define TOF_MOUNT_X_CM           { 5.2f,  5.4f,  5.2f,  4.6f }
#define TOF_MOUNT_Y_CM           { 1.5f,  0.0f, -1.5f, -2.6f }
#define TOF_MOUNT_ANGLE_RAD      { 0.5236f, 0.0f, -0.5236f, -1.5708f }
#define TOF_HALF_FOV_RAD         0.218f    /* VL53L0X cone: 25 deg full angle */
#define TOF_TIMING_BUDGET_US     20000U
#define TOF_MAX_VALID_MM         2000U
#define TOF_HALT_MM              { 80U, 80U, 80U, 40U }   /* emergency halt per sensor */
#define TOF_HALT_CLEAR_EXTRA_MM  30U
#define TOF_HALT_SAMPLES         2

/* ---- Random-cube voting ----------------------------------------------- */
#define VOTE_MAX_RANGE_CM        80.0f     /* TUNE: beyond this the 25 deg cone is too wide to tell spots apart */
#define VOTE_MISS_MAX_RANGE_CM   70.0f     /* only trust "saw nothing" this close */
#define VOTE_HIT_TOL_CM          8.0f
#define VOTE_MIN_HITS            6
#define VOTE_COMMIT_MARGIN_CM    12.0f     /* stop this far before the paths split */
#define VOTE_HOLD_MS             2500U     /* wait at the split, then take the best guess */
#define VOTE_DEFAULT_A           1         /* hypothesis before any evidence (0..2) */
#define VOTE_DEFAULT_B           1

/* ---- Safety guard ------------------------------------------------------ */
#define GUARD_BRAKE_MS           120U
#define GUARD_BACKOFF_MS         350U
#define GUARD_PIVOT_MS           160U
#define GUARD_BACKOFF_CMS        10.0f
#define GUARD_PIVOT_CMS          8.0f      /* wheel speed while pivoting inward */
#define GUARD_TOF_BLOCK_MS       1500U     /* blocked this long -> back off and retry */
#define GUARD_TOF_MAX_RETRIES    3         /* then wait for the team (recovery) */
#define PICKUP_TILT_G            0.57f     /* ~35 deg; 0 disables pickup detection */
#define PICKUP_TILT_MS           150U

/* ---- Manual mapping (Run 1) -------------------------------------------- */
#define MANUAL_SPEED_CMS         20.0f
#define MANUAL_TURN_RADS         2.0f
#define MANUAL_CMD_TIMEOUT_MS    1000U     /* dead-man; 0 disables */

/* ---- Start procedure --------------------------------------------------- */
#define START_DELAY_MS           300U      /* after the button is released */
#define START_HEADING_RAD        1.5707963f

#endif
