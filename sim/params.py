"""Hardware, arena and rule parameters for the Micromouse simulation.

Every value is traced to a source. Values that must still be confirmed on the
physical robot are marked `# MEASURE:`; values that are an assumption (the
source does not state them) are marked `# ASSUMED:`.

Sources
-------
* docs/Luat thi Nhung.pdf (12/10/2026)   - arena, obstacles, scoring
* hardware/Mircomouse.kicad_pcb (Konnect) - board outline, sensor mount poses
* hardware/*.kicad_sch (Konnect netlist)  - rails, resistor values, pin map
* docs/O1CN01*.{jpg,webp} (seller sheet)  - N20 gearmotor table, drawing, encoder
* docs/GPIO_MAP.md                        - peripherals
* firmware/app/robot_config.h             - controller limits

Units: centimetres, seconds, degrees where noted.
"""

from __future__ import annotations

import math
from dataclasses import dataclass

# --------------------------------------------------------------------------
# Arena and rules (12/10/2026)
# --------------------------------------------------------------------------
RULES_VERSION = "2026-10-12"
ARENA_W = 180.0            # cm, X
ARENA_H = 120.0            # cm, Y
TILE = 60.0                # floor tile; the U is 5 tiles (o 1..5)
OBSTACLE_SIZE = 10.0       # foam cube 10 x 10 x 10
FORBIDDEN = (60.0, 0.0, 120.0, 60.0)   # "CAM DI TAT" centre block
# Black tape is laid OUTSIDE the lane edge ("dan sat ngoai mep lan").
TAPE_WIDTH = 2.0           # MEASURE: ~2.2 cm on the rule drawing

N_STATIC = 17
N_RANDOM = 1
N_RANDOM_CANDIDATES = 4    # marked spots in tile 4 (right corner) + tile 5 (goal)

PARTS_STRAIGHT = 6         # tiles 1, 3, 5 -> 6 parts each (10 cm)
PARTS_CORNER = 3           # tiles 2, 4   -> 3 parts each (rays from the inner corner)
N_PARTS = 3 * PARTS_STRAIGHT + 2 * PARTS_CORNER   # 24

SCORE_STATIC = 10.0
SCORE_RANDOM = 15.0
SCORE_GOAL = 40.0
SCORE_CLEAN = 10.0
SPEED_T_MAX = 240.0        # speed bonus = (240 - t) / 6, only when finished
SPEED_DIV = 6.0
PEN_WHEEL_OUT = 5.0        # a wheel fully beyond the tape, per occurrence
PEN_DISPLACE = 5.0         # cube knocked off its mark (and it scores nothing)
PEN_ADJUST = 10.0          # "chinh xe", per occurrence
RUN2_TIME_LIMIT = 240.0    # 4 min (+ unused run-1 time)

# --------------------------------------------------------------------------
# Chassis (robot frame: origin at the axle centre, x forward, y left)
# --------------------------------------------------------------------------
BOARD_LENGTH_MM = 90.15    # Konnect get_board_extents
BOARD_WIDTH_MM = 81.65
WHEEL_RADIUS = 1.71        # cm, measured 08/11/2026 (3 x 100 cm pushes, 7803 counts); nominal 32 mm wheel
WHEEL_BASE = 7.2           # cm, track
WHEEL_WIDTH = 0.9          # MEASURE
# Axle position on the board, from the PCB: the wheel cut-outs span board
# x = 111.785 .. 149.785 mm (centre 130.79) and the N20 bracket holes H1..H4
# sit at x = 121.54 / 139.70 mm (centre 130.62). The board edge is at
# x = 101.135 .. 191.135 mm, its centreline at y = 99.19 mm.
AXLE_BOARD_X_MM = 130.7
BOARD_CENTRE_Y_MM = 99.19
BODY_FRONT = 6.3           # cm ahead of the axle: board edge 6.04 + ToF modules (MEASURE)
BODY_REAR = 3.0            # cm behind the axle: board edge 2.96 (MEASURE: HM-10 overhang)
BODY_HALF_WIDTH = 4.1      # cm (board 8.17 cm; wheel outer faces at +/-4.05)
CASTER_X = 4.5             # MEASURE: ball caster ahead of the axle (counts as a wheel)
ROBOT_LENGTH = BODY_FRONT + BODY_REAR   # 9.3 cm  (rule cap 15)
ROBOT_WIDTH = 2.0 * BODY_HALF_WIDTH     # 8.2 cm  (rule cap 10)
ROBOT_MASS_G = 120.0       # MEASURE

# --------------------------------------------------------------------------
# Drive train: N20 gearmotor + hall encoder (seller sheet in docs/)
#
#   6 V rows of the table     no-load          rated                 stall
#   ratio 1:30                500 rpm 30 mA    400 rpm 150 mA        1.2 kg.cm 300 mA
#                                              0.15 kg.cm
#   ratio 1:50                300 rpm 30 mA    240 rpm 150 mA        1.6 kg.cm 300 mA
#
# 500 rpm at 6 V is the 1:30 row (1:50 would be 300 rpm), so the ratio is no
# longer a guess. The same motor does 250 rpm at 3 V and 1000 rpm at 12 V.
# Encoder: 7 PPR on the motor shaft, two hall channels (A/B square wave),
# 3.3-5 V supply, 100 kHz. Connector ZH1.5-6P in the order
# M2 / VCC / C2 (B) / C1 (A) / GND / M1.
# --------------------------------------------------------------------------
MOTOR = "N20 gearmotor 6 V 1:30 (500 rpm) + 7 PPR hall encoder"
MOTOR_RATED_V = 6.0
MOTOR_RPM_NOLOAD = 500.0   # output shaft, at MOTOR_RATED_V
MOTOR_RPM_RATED = 400.0
MOTOR_I_NOLOAD_A = 0.030
MOTOR_I_RATED_A = 0.150
MOTOR_I_STALL_A = 0.300
MOTOR_TORQUE_RATED_KGCM = 0.15
MOTOR_TORQUE_STALL_KGCM = 1.2
MOTOR_MASS_G = 9.0
GEAR_RATIO = 30.0          # MEASURE: nominal; 10 wheel turns should read 8400 counts
ENCODER_PPR = 7            # magnet pole pairs on the motor shaft
ENCODER_QUADRATURE = 4
ENCODER_MAX_HZ = 100_000   # hall sensor bandwidth
# Speed the PID can count on. The torque needed here (~0.005 kg.cm per wheel
# at 60 cm/s^2) is 3 % of the rated torque, so the motor runs close to its
# no-load speed; 0.85 leaves room for a sagging battery and friction.
MOTOR_USABLE_FRAC = 0.85
MOTOR_TAU = 0.06           # s, first-order wheel-speed response (TUNE)
DRV_VM_MAX = 10.8
DRV_CURRENT_PEAK_A = 1.5
PWM_FREQ_HZ = 20_000

# --------------------------------------------------------------------------
# Power
# --------------------------------------------------------------------------
BATTERY = "LiPo 2S"
VBATT_MIN = 6.0
VBATT_MAX = 8.4

# --------------------------------------------------------------------------
# Sensors - poses measured on the PCB (Mircomouse.kicad_pcb)
# --------------------------------------------------------------------------
TOF_MODEL = "VL53L0X"
# (label, x fwd cm, y left cm, facing deg CCW from straight ahead), XSHUT_1..4.
# Measured from axle centre to true header centres/angles on Mircomouse.kicad_pcb (26/11/2026):
# J3: +45 deg, J4: +10 deg, J5: -10 deg, J6: -45 deg.
TOF_MOUNTS = (
    ("L45", 5.40, 3.41, 45.0),    # J3  XSHUT_1 0x30 (+45 deg Diag-L)
    ("L10", 5.67, 1.35, 10.0),    # J4  XSHUT_2 0x31 (+10 deg Front-L)
    ("R10", 5.67, -1.28, -10.0),  # J5  XSHUT_3 0x32 (-10 deg Front-R)
    ("R45", 5.40, -3.45, -45.0),  # J6  XSHUT_4 0x33 (-45 deg Diag-R)
)
TOF_HALF_FOV_DEG = 12.5    # datasheet 25 deg full cone
TOF_RANGE_MAX = 200.0      # cm, datasheet
# MEASURE: the sensor sits ~3 cm above the floor, so the lower half of the cone
# grazes the floor from ~14 cm out; trust less than the datasheet range.
TOF_RANGE_EFFECTIVE = 80.0
TOF_RATE_HZ = 30.0         # 4 sensors, 20 ms timing budget each
TOF_NOISE_FRAC = 0.03
TOF_NOISE_MIN = 0.5        # cm

IMU_MODEL = "MPU6050"

# Two ITR1502SR40A SMD reflective sensors on the bottom side (ADC1_IN8 / IN9),
# positioned symmetrically at x = 4.87 cm ahead of the axle, y = +/-3.27 cm (span 6.54 cm).
LINE_SENSORS = (
    ("L", 4.87, 3.27),     # SENS1 -> PB0 (ITR1502SR40A)
    ("R", 4.87, -3.27),    # SENS2 -> PB1 (ITR1502SR40A, disabled in hardware)
)
LINE_ENABLED = (True, False)  # SENS1 (PB0) active; SENS2 (PB1) hardware broken & disabled

I2C_FREQ_HZ = 400_000

# --------------------------------------------------------------------------
# Control (firmware/app/robot_config.h)
# --------------------------------------------------------------------------
V_CRUISE = 25.0            # cm/s, firmware CRUISE_SPEED_CMS
A_ACCEL = 120.0            # cm/s^2
A_DECEL = 150.0
A_LAT = 90.0               # cm/s^2 lateral limit used to slow down in curves
W_MAX = 5.5                # rad/s
LOOKAHEAD = 10.0           # cm
PIVOT_HEADING_ERR = 1.05   # rad
PIVOT_OMEGA = 2.0          # rad/s


@dataclass(frozen=True)
class HardwareParams:
    """All physical constants in one place, so the sim and the firmware agree."""

    arena_w: float = ARENA_W
    arena_h: float = ARENA_H
    obstacle_size: float = OBSTACLE_SIZE
    tape_width: float = TAPE_WIDTH

    body_front: float = BODY_FRONT
    body_rear: float = BODY_REAR
    body_half_width: float = BODY_HALF_WIDTH
    caster_x: float = CASTER_X
    wheel_radius: float = WHEEL_RADIUS
    wheel_base: float = WHEEL_BASE
    wheel_width: float = WHEEL_WIDTH
    mass_g: float = ROBOT_MASS_G

    motor_rpm: float = MOTOR_RPM_NOLOAD
    motor_rated_v: float = MOTOR_RATED_V
    gear_ratio: float = GEAR_RATIO
    motor_usable_frac: float = MOTOR_USABLE_FRAC
    motor_tau: float = MOTOR_TAU

    v_cruise: float = V_CRUISE
    a_accel: float = A_ACCEL
    a_decel: float = A_DECEL
    a_lat: float = A_LAT
    w_max: float = W_MAX
    lookahead: float = LOOKAHEAD

    # -- derived from the 500 rpm motor ----------------------------------
    @property
    def wheel_v_free(self) -> float:
        """No-load wheel rim speed at the rated voltage (cm/s)."""
        return self.motor_rpm / 60.0 * 2.0 * math.pi * self.wheel_radius

    @property
    def wheel_v_max(self) -> float:
        """Wheel speed the speed loop can actually hold under load (cm/s)."""
        return self.wheel_v_free * self.motor_usable_frac

    @property
    def encoder_counts_per_wheel_rev(self) -> float:
        return ENCODER_PPR * ENCODER_QUADRATURE * self.gear_ratio

    @property
    def counts_per_cm(self) -> float:
        return self.encoder_counts_per_wheel_rev / (2.0 * math.pi * self.wheel_radius)

    @property
    def winding_ohms(self) -> float:
        """Armature resistance from the stall point (V / I_stall)."""
        return self.motor_rated_v / MOTOR_I_STALL_A

    @property
    def ks_volts(self) -> float:
        """Voltage that only overcomes friction (no-load current x R): PID_KS_V."""
        return MOTOR_I_NOLOAD_A * self.winding_ohms

    @property
    def kv_volts_per_cms(self) -> float:
        """Back-EMF per wheel speed, firmware PID_KV_V_PER_CMS."""
        return (self.motor_rated_v - self.ks_volts) / self.wheel_v_free

    @property
    def wheel_force_rated_n(self) -> float:
        """Push of one wheel at the rated torque (N)."""
        return MOTOR_TORQUE_RATED_KGCM * 9.81 / self.wheel_radius

    @property
    def encoder_hz_max(self) -> float:
        """Per-channel encoder frequency at the no-load speed."""
        return self.motor_rpm * self.gear_ratio / 60.0 * ENCODER_PPR

    # -- legacy names used by env.py / rl_baseline.py --------------------
    @property
    def robot_length(self) -> float:
        return self.body_front + self.body_rear

    @property
    def robot_width(self) -> float:
        return 2.0 * self.body_half_width

    @property
    def v_max(self) -> float:
        return self.wheel_v_max

    @property
    def a_max(self) -> float:
        return self.a_accel

    @property
    def diagonal(self) -> float:
        return math.hypot(self.arena_w, self.arena_h)


DEFAULT = HardwareParams()


if __name__ == "__main__":
    p = DEFAULT
    print(f"Micromouse hardware parameters (rules {RULES_VERSION})")
    print(f"  arena        {p.arena_w:.0f} x {p.arena_h:.0f} cm, {N_STATIC} static + {N_RANDOM} random cube")
    print(f"  body         {p.robot_length:.1f} x {p.robot_width:.1f} cm (rule cap 15 x 10)")
    print(f"  wheel R/base {p.wheel_radius:.1f} / {p.wheel_base:.1f} cm")
    print(f"  motor        N20 {p.motor_rpm:.0f} rpm @ {p.motor_rated_v:.0f} V, gear 1:{p.gear_ratio:.0f}, "
          f"R = {p.winding_ohms:.0f} ohm, rated push {p.wheel_force_rated_n:.2f} N/wheel")
    print(f"  wheel speed  free {p.wheel_v_free:.1f} cm/s, usable {p.wheel_v_max:.1f} cm/s")
    print(f"  encoder      {p.encoder_counts_per_wheel_rev:.0f} counts/wheel-rev = "
          f"{p.counts_per_cm:.1f} counts/cm, <= {p.encoder_hz_max:.0f} Hz/channel")
    print(f"  PID_KV / KS  {p.kv_volts_per_cms:.4f} V per cm/s / {p.ks_volts:.2f} V")
    print(f"  ToF fan      {[m[3] for m in TOF_MOUNTS]} deg, cone +/-{TOF_HALF_FOV_DEG} deg, "
          f"trusted to {TOF_RANGE_EFFECTIVE:.0f} cm")
    print(f"  ITR1502      {[(m[1], m[2]) for m in LINE_SENSORS]} (x fwd, y left)")
