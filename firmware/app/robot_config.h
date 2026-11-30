/* Robot, sensor and strategy constants - the one file to edit when tuning.
 *
 * MEASURE = must be measured on the real robot before trusting the run.
 * TUNE    = a sane starting point, expected to change on the bench.
 * Units: cm, s, rad unless the name says otherwise.
 */
#ifndef ROBOT_CONFIG_H
#define ROBOT_CONFIG_H

/* ---- Drive train (sim/params.py) -------------------------------------- */
#define WHEEL_RADIUS_CM          1.71f     /* 08/11/2026: 3 pushes over a taped 100 cm, mean 7803 counts (was 1.6, read 7 % short) */
#define WHEEL_TRACK_CM           7.2f
/* N20 6 V / 500 rpm = the 1:30 gearbox (seller table in docs/): 7 PPR x4 x 30.
 * MEASURE: turn a wheel 10 times by hand, the counter should move 8400. */
#define ENC_COUNTS_PER_WHEEL_REV 840.0f
#define CM_PER_COUNT             (6.2831853f * WHEEL_RADIUS_CM / ENC_COUNTS_PER_WHEEL_REV)

/* MEASURE: +1/-1 so that "forward" drives both wheels forward and both
 * encoders count up. Check with the bench sketch (bench/bench.ino).
 * Hardware note: DRV8833 left channel AO1/AO2 polarity is inverted relative to right.
 * Setting MOTOR_LEFT_SIGN = -1 makes both wheels spin FORWARD together.
 * LEFT in these four signs is the channel the PCB labels left (MOT_IN1/2,
 * TIM3). It drives the car's RIGHT wheel: on the car, a CCW turn raised the
 * yaw while the "right minus left" encoder rate fell. drv8833_set() and
 * control_tick() cross the channels, so everything above them is true left. */
#define MOTOR_LEFT_SIGN          (-1)
#define MOTOR_RIGHT_SIGN         (+1)
#define ENC_LEFT_SIGN            (+1)
#define ENC_RIGHT_SIGN           (-1)
#define IMU_GYRO_Z_SIGN          (+1)      /* +1 when a left (CCW) turn reads positive */
/* 08/11/2026: 5 hand turns each way read 1726 and 1743 deg of 1800 (chip
 * scale error, the +-500 dps setting is right); at 1.038 they read 1806 and
 * 1812. Mean of both sessions. Re-measure with $SET,GYRO_K. */
#define IMU_GYRO_SCALE           1.035f

/* ---- Wheel speed loop (200 Hz) ----------------------------------------
 * Feed-forward from the motor table at 6 V: stall 300 mA -> R = 20 ohm,
 * no-load 30 mA -> 0.6 V lost to friction, the other 5.4 V is back-EMF at
 * 500 rpm = 83.8 cm/s on the 32 mm wheel. `python -m sim.params` prints them. */
#define PID_KV_V_PER_CMS         0.0645f   /* TUNE: back-EMF, volts per cm/s */
#define PID_KS_V                 0.60f     /* TUNE: static friction, volts */
#define PID_KP_V_PER_CMS         0.045f    /* TUNE: scaled with KV, same loop gain as before */
#define PID_KI_V_PER_CM          0.50f     /* TUNE */
#define PID_KD_V_S2_PER_CM       0.0f      /* TUNE: derivative on measurement (damping) */
#define PID_MAX_VOLTS            6.0f      /* motor rating; the 2S pack reaches 8.4 V */
#define MOTOR_SLEW_RATE_DUTY_MAX 0.20f     /* Argon: max duty change per 5ms loop to prevent inductive spikes */
#define VBAT_NOMINAL_V           7.4f
#define VBAT_DIVIDER             4.03f     /* (100k + 33k) / 33k */
#define VBAT_DIODE_DROP_V        0.0f      /* P-FET AO3401A (Q1) reverse protection, negligible drop */
#define VBAT_LOW_V               6.6f
/* ---- Battery protection (2S LiPo, no BMS). All checks need vbat > 5 V:
 * on USB alone the divider reads ~0 V. ----------------------------------- */
#define VBAT_PREFLIGHT_MIN_V     6.6f      /* resting floor to allow a run (3.3 V/cell) */
#define VBAT_RUN_CUTOFF_V        6.1f      /* sustained in-run cut-off (~3.05 V/cell) */
#define VBAT_BROWNOUT_CRITICAL_V 5.6f      /* stop at once */
#define VBAT_SAG_DEBOUNCE_MS     300U      /* cornering sags last 100-200 ms */
#define LOOP_BUDGET_US           350U      /* 1 kHz tick must finish within this (reported in $L) */

/* ---- Trajectory tracking ---------------------------------------------- */
#define CRUISE_SPEED_CMS         25.0f     /* fast & smooth default (~10 s lap; raise to 32-45 via Hub presets) */
#define MIN_SPEED_CMS            8.0f
#define ACCEL_CMS2               120.0f
#define DECEL_CMS2               150.0f
#define OMEGA_MAX_RADS           5.5f
#define LOOKAHEAD_CM             10.0f     /* default fallback lookahead */
#define LOOKAHEAD_MIN_CM         7.0f      /* tight lookahead in curves to eliminate corner-cutting */
#define LOOKAHEAD_MAX_CM         14.0f     /* smooth stability on straight segments up to 45 cm/s */
#define LOOKAHEAD_KV_S           0.14f     /* adaptive scaling: Ld = clamp(MIN + KV * v, MIN, MAX) */
#define PIVOT_HEADING_ERR_RAD    1.05f     /* beyond this, turn in place first */
#define PIVOT_OMEGA_RADS         2.0f
#define PIVOT_OMEGA_MIN_RADS     1.5f      /* smooth pivot ramp floor (prevents tire squeal/slip) */
#define PIVOT_OMEGA_MAX_RADS     4.0f      /* smooth pivot ramp ceiling */
/* Lateral (centripetal) acceleration limit for cornering: a_lat = v^2 / R
 * <= 4.2 m/s^2 -> a full R = 8.5 cm fillet runs up to ~59.7 cm/s. */
#define A_LAT_MAX_CMS2           420.0f    /* 4.2 m/s^2 */
#define PP_XTE_GAIN              0.75f     /* cross-track pull-in fraction (tight corner tracking at 25-45 cm/s) */
#define YAW_RATE_DAMP_GAIN       0.35f     /* Gyro yaw-rate feedback damping in 200 Hz loop (0 = off) */
#define O4_SCAN_MAX_CMS          28.0f     /* smooth speed cap while scanning unconfirmed O4/O5 at high CRUISE */

/* ---- Line sensors (ITR1502SR40A on ADC1 IN8/IN9) ---------------------
 * Everlight ITR1502SR40A/TR8 SMD reflective photointerrupters (SENS1, SENS2).
 * Optimal ground clearance / focal distance: 4.0 mm (range 1.0..6.0 mm).
 * Mapped to ADC1_IN8 (PB0, Left = SENS1) and ADC1_IN9 (PB1, Right = SENS2).
 * IR LED emitters enabled via PA8 (LINE_LED_EN -> N-FET Q2).
 * 1: emitter-follower with 22k pull-down: white floor reads HIGH and black tape LOW.
 * Position from axle center: x = +4.87 cm, y = +/-3.27 cm (span 6.54 cm).
 * 22/11/2026: SENS2 (PB1) hardware broken & closed; single-sensor SENS1 (PB0) active. */
#define LINE_LEFT_ENABLE         1         /* SENS1 (PB0 / ADC1_IN8) fitted */
#define LINE_RIGHT_ENABLE        0         /* SENS2 (PB1 / ADC1_IN9) hardware broken & closed */
#define LINE_GUARD_ENABLE        1         /* compile-time ADC watchdog guard active for enabled sensor(s) */
#define LINE_GUARD_DEFAULT_EN    0         /* runtime LINE_EN default (0 = safe until SENS1 calibrated on track) */
/* 02/11: $TEST,BTN shows PA15/SW4 held LOW in BOTH pull configurations -
 * the SW4 net is shorted to GND (stuck button / wrong net). SW3/PB5 reads
 * correctly, so the physical button functions moved to SW3: tap = ARMED
 * <-> MANUAL toggle (bench mode), hold 1.5 s = run, during a run = e-stop.
 * Re-enable SW4 here once its wiring is repaired. */
#define BUTTONS_ENABLE           1
#define LINE_TAPE_IS_LOW         1
#define LINE_DEFAULT_THRESHOLD   1800      /* used until the floor is calibrated */
#define LINE_CONFIRM_SAMPLES     3         /* consecutive 1 kHz samples */
#define LINE_GUARD_OFF_START_CM  25.0f     /* guard off while crossing the start line */
#define LINE_GUARD_OFF_END_CM    32.0f     /* ... and the finish line */
#define LINE_MOUNT_X_CM          4.87f
#define LINE_MOUNT_Y_SPAN_CM     6.54f

/* ---- ToF array --------------------------------------------------------
 * Order follows XSHUT_1..4 (J3: Diag-L +45 deg, J4: Front-L +10 deg,
 * J5: Front-R -10 deg, J6: Diag-R -45 deg).
 * True header-centre mount pose relative to axle (Mircomouse.kicad_pcb, verified 26-30/11/2026):
 * x forward, y left, angle CCW from straight ahead (+X). */
#define TOF_COUNT                4
#define TOF_MOUNT_X_CM           { 5.40f,  5.67f,  5.67f,  5.40f }
#define TOF_MOUNT_Y_CM           { 3.41f,  1.35f, -1.28f, -3.45f }
#define TOF_MOUNT_ANGLE_RAD      { 0.7854f, 0.1745f, -0.1745f, -0.7854f }
#define TOF_HALF_FOV_RAD         0.218f    /* VL53L0X cone: 25 deg full angle */
/* Verified from physical car photos (30/11/2026): all 4 VL53L0X are mounted horizontally (0 deg).
 * Keep configurable scale: 1.0f for horizontal, cos(pitch) if tilted upward. */
#define TOF_HORIZ_SCALE          1.0f
#define TOF_HORIZ_SCALE_MAX_MM   2000U
#define TOF_TIMING_BUDGET_US     20000U
#define TOF_MAX_VALID_MM         2000U
/* Two halt distances. The car knows the map, so a return that a static cube
 * accounts for is expected. Geometric split: the +-45 deg diagonals only brake
 * for a flank scrape (25 mm -> ~1.1 cm side clearance), the +-10 deg fronts
 * keep 40 mm against a head-on hit. Unknown return: halt early enough to stop. */
#define TOF_HALT_MM              { 25U, 40U, 40U, 25U }   /* Diag-L, Front-L, Front-R, Diag-R */
#define TOF_UNKNOWN_HALT_MM      110U      /* a return no static cube explains */
#define TOF_STATIC_TOL_CM        10.0f     /* TUNE: odometry drift allowed when matching a static cube */
#define TOF_HALT_CLEAR_EXTRA_MM  30U
#define TOF_HALT_SAMPLES         2
#define TOF_FLANK_CLEARANCE_CM   8.5f      /* Argon: keep clearance until axle (6.5cm behind) clears obstacle */

/* ---- Wall re-localization (diagonal ToF pair, XSHUT_1 + XSHUT_4) --------
 * While the car runs straight between two walls, the +-40 deg diagonal
 * sensors measure the clearance to each side. The odometry pose is nudged
 * toward the corridor centre at TOF_REALIGN_GAIN per second: integral
 * action on the measured offset, so the steady-state tracking error decays
 * to the mount tolerance instead of persisting. The window is the
 * PERPENDICULAR clearance (beam x sin 40 deg): in a 16.8 cm cell the
 * centred car reads 45/54 mm and one side leaves the window beyond ~2 cm
 * off centre, which switches the correction off (pure pursuit owns the
 * big corrections). MEASURE the mount y values - the centre offset is
 * compensated with (TOF_MOUNT_Y_CM[0] + TOF_MOUNT_Y_CM[3]) / 2. */
#define TOF_REALIGN_GAIN         1.5f      /* 1/s: pose-bias time constant ~0.7 s */
#define TOF_REALIGN_OMEGA_MAX    0.4f      /* rad/s: pause the nudge while turning */
#define TOF_REALIGN_MAX_STEP_CM  0.1f      /* single-call nudge cap */
#define TOF_WALL_MIN_MM          25        /* perpendicular clearance window */
#define TOF_WALL_MAX_MM          65

/* ---- Safety guard ------------------------------------------------------ */
#define GUARD_BRAKE_MS           80U       /* Argon: firm stop within 80ms */
#define GUARD_BACKOFF_MS         150U      /* Argon: controlled short backoff ~2cm instead of blind 350ms */
#define GUARD_PIVOT_MS           120U      /* gentle 15 deg pivot inward */
#define GUARD_BACKOFF_CMS        7.0f      /* controlled reverse speed */
#define GUARD_PIVOT_CMS          6.0f      /* wheel speed while pivoting inward */
#define GUARD_TOF_BLOCK_MS       500U      /* blocked this long -> back off and retry (29/11 real-car tuned) */
#define GUARD_TOF_CLEAR_MS       300U      /* continuous clear required to reset halt timer (anti-flicker) */
#define GUARD_TOF_MAX_RETRIES    3         /* then wait for the team (recovery) */
#define GUARD_LINE_MAX_RETRIES   3U        /* tape episodes before handing back to the operator */
#define PICKUP_TILT_G            0.57f     /* ~35 deg; 0 disables pickup detection */
#define PICKUP_TILT_MS           150U

/* ---- Manual mapping (Run 1) -------------------------------------------- */
#define MANUAL_SPEED_CMS         20.0f
#define MANUAL_TURN_RADS         2.0f
#define MANUAL_CMD_TIMEOUT_MS    1000U     /* dead-man; 0 disables */

/* ---- Ground-station link (docs/TELEMETRY_PROTOCOL.md) -------------------
 * Rule 8.2 allows Bluetooth for map scanning and telemetry only. Bench mode
 * additionally accepts $SET/$DEF/$CAL/$RUN; whatever the mode, nothing but
 * $STOP/$PING/$GET/$TLM/$STAT is accepted while the car is running.
 * Set LINK_BENCH_MODE to 0 for competition.
 * Binary hub protocol (app/binlink.c, desktop_hub/): drive frames @30 Hz,
 * telemetry @10 Hz, and a 500 ms dead-man that stops MANUAL driving when
 * the laptop goes silent (an autonomous run keeps going). DRIVE is allowed
 * like the ASCII W/A/S/D keys: manual drive only, the safety guard still
 * owns ToF/tilt overrides. */
#ifndef LINK_BENCH_MODE
#define LINK_BENCH_MODE          1
#endif

/* Taught run defaults: all of them can be changed from the hub ($SET, $SAVE). */
#define TAUGHT_REC_MAX_CMS       15.0f     /* teaching speed cap: near the replay speed, same slip and ToF lag */
#define TAUGHT_CORRIDOR_CM       5.5f      /* half corridor a front ToF return blocks; half-body 4.1 cm, gated to O4-O5 (x > 85) */
#define TAUGHT_DIAG_HALT_MM      15.0f     /* diagonal halt: 28 mm is still 1.7 cm clear of the body */
#define TAUGHT_FENCE_CM          15.0f     /* a detour may not plan further from the taught path */
#define TAUGHT_FENCE_RUN_CM      18.0f     /* a run straying further stops: the software stand-in for tape */
#define TAUGHT_DETOUR_SIDE_CM    12.0f     /* half a 10 cm cube, half the car and a margin */
#define TAUGHT_DETOUR_MAX        1.0f      /* per run: allow 1 if-else detour for the 1 random obstacle in Lap 2 */
#define TAUGHT_EARLY_MIN_MM      150.0f    /* front return seen in time to steer without stopping */
#define TAUGHT_EARLY_MAX_MM      450.0f    /* horizontal 4 ToF see 10 cm cubes cleanly out to ~45-60 cm */
#define TAUGHT_FIX_GAIN          0.03f     /* ToF correction per sample, about 50 samples/s per sensor */
#define TAUGHT_FIX_MAX_CM        4.0f      /* the most a start error can be; more means bad readings */
/* Binary MODE RUN/RESUME from the hub (the reliable, acknowledged start).
 * Independent of LINK_BENCH_MODE so a competition build can still start
 * from the hub if the jury allows it; 0 = SW3 is the only start. */
#ifndef HUB_START_ENABLE
#define HUB_START_ENABLE         1
#endif
#define LINK_TLM_DEFAULT_HZ      0U        /* 0: clean binary binlink only. Set >0 via $TLM command if needed */
#define LINK_TLM_MAX_HZ          100U

/* ---- Binary hub protocol (binlink.c) ------------------------------------ */
#define BINLINK_FAILSAFE_MS      1200U     /* no valid frame -> hook_link_lost() (relaxed from 500ms to tolerate BLE RF noise) */
#define BINLINK_DRIVE_MAX_CMS    75.0f     /* 100% wheel command at 200 Hz loop input (6V rated motor top speed) */
#define BINLINK_TURBO_CMS        90.0f     /* 100% with the turbo flag set */
#define BINLINK_TURN_MAX_RADS    3.0f      /* full differential steering */

/* ---- Start procedure ---------------------------------------------------
 * The run starts at pose (0, 0, START_HEADING_RAD): the origin is the car
 * itself when START is released, +Y straight ahead. */
#define START_DELAY_MS           1500U     /* 1.5 s settle delay after trigger */
#define AUTO_START_WAIT_MS       2000U     /* PWR-ON auto-start wait after gyro ready (SW3/SW4 broken) */
#define START_HEADING_RAD        1.5707963f

#endif
