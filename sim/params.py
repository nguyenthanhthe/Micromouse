"""Hardware and arena parameters for the Micromouse simulation.

Every value here is traced to a source in this repository (no guesses). Values
that still need to be measured on the physical robot are marked
`# MEASURE:` with the formula to fill them in.

Sources
-------
* docs/GPIO_MAP.md                - pin map, peripherals, rail assignments
* docs/BOM.md                     - module list, part values
* docs/POWER.md                   - battery, currents, rail voltages
* docs/PLAN.md                    - board outline 90.0 x 81.5 mm
* docs/COMPONENT_PLACEMENT_AND_COG_REVISION_PLAN.md - mass, CoG, wheel base
* docs/PATH_PLANNING_PLAN.md      - kinematics limits, arena model
* docs/Luat thi Nhung chinh thuc.pdf - arena size, obstacle size, scoring

Units: centimetres, seconds, grams, degrees where noted.
"""

from __future__ import annotations

from dataclasses import dataclass, field

# --------------------------------------------------------------------------
# Arena (rules 04/10/2026)
# --------------------------------------------------------------------------
ARENA_W = 180.0            # cm, X
ARENA_H = 120.0            # cm, Y
OBSTACLE_SIZE = 10.0       # cm, foam cube 10 x 10 x 10
TAPE_HALF = 1.5            # cm, half the black-tape width
FORBIDDEN = (60.0, 0.0, 120.0, 60.0)   # "CAM DI TAT" centre block
START = (30.0, 0.0, 90.0)  # x, y, heading deg (facing up)
GOAL = (150.0, 0.0, 270.0)  # facing down

# Random-cube draw: one cube per box, 6 candidate positions per box, both boxes
# on the right leg (box A = "right-corner cell", box B = "goal cell").
RANDOM_BOXES = ("A", "B")
RANDOM_POSITIONS_PER_BOX = 6

# --------------------------------------------------------------------------
# Robot chassis
# --------------------------------------------------------------------------
BOARD_LENGTH_MM = 90.0     # PLAN.md: Edge.Cuts 90.0 x 81.5 mm
BOARD_WIDTH_MM = 81.5
ROBOT_LENGTH = 15.0        # cm, rules cap <= 15 x 10 (board is smaller)
ROBOT_WIDTH = 10.0
ROBOT_MASS_G = 120.0       # COMPONENT_PLACEMENT...: total robot mass
WHEEL_RADIUS = 1.6         # cm, 32 mm wheel
WHEEL_BASE = 7.2           # cm, 72 mm track
CASTER_LOAD_FRAC = 0.169   # front caster carries 16.9 % of weight

# --------------------------------------------------------------------------
# Drive train
# --------------------------------------------------------------------------
MOTOR = "N20 gearmotor + magnetic encoder"
MOTOR_DRIVER = "DRV8833 dual H-bridge"
DRV_VM_MIN = 2.7           # V (BOM.md)
DRV_VM_MAX = 10.8
DRV_CURRENT_CONT_A = 1.2   # A per channel
DRV_CURRENT_PEAK_A = 1.5
PWM_FREQ_HZ = 20_000       # TIM2 CH1-4

# MEASURE: encoder counts per wheel revolution.
#   The N20 encoder is a magnetic quadrature encoder; counts = PPR * 4 * gear.
#   Typical N20: 7 PPR magnetic -> 28 counts/motor-rev; gear ratio is printed on
#   the motor (e.g. 1:50).  counts_per_wheel_rev = 28 * gear_ratio.
#   Then counts_per_cm = counts_per_wheel_rev / (2*pi*WHEEL_RADIUS).
#   Fill ENCODER_COUNTS_PER_WHEEL_REV after a bench spin test; the default below
#   assumes 1:50, which is the common lkcg.vn N20 variant.
ENCODER_COUNTS_PER_WHEEL_REV = 28 * 50      # = 1400 (MEASURE)
ENCODER_QUADRATURE = 4

# --------------------------------------------------------------------------
# Power
# --------------------------------------------------------------------------
BATTERY = "LiPo 2S"
VBATT_MIN = 6.0            # V
VBATT_MAX = 8.4
RAIL_5V0 = 5.0
RAIL_3V3 = 3.3

# --------------------------------------------------------------------------
# Sensors
# --------------------------------------------------------------------------
TOF_MODEL = "VL53L0X"
TOF_COUNT = 4
TOF_RANGE_MAX = 200.0      # cm (datasheet ~2 m, use conservative cap)
TOF_I2C_ADDRS = (0x30, 0x31, 0x32, 0x33)   # assigned via XSHUT order
TOF_ANGLES_DEG = (-45.0, -15.0, 15.0, 45.0)  # chevron fan

IMU_MODEL = "MPU6050"      # 6-axis, shares I2C1, INT -> PC13

# Downward floor line sensors (TCRT5000 + LM393 module), used as edge guard.
LINE_SENSOR_OFFSETS_CM = (-4.4, -2.2, 0.0, 2.2, 4.4)  # 5-channel module pitch ~22 mm

I2C_FREQ_HZ = 400_000

# --------------------------------------------------------------------------
# Control limits (design targets, tune on the real robot)
# --------------------------------------------------------------------------
V_MAX = 45.0               # cm/s cruise
W_MAX = 4.0                # rad/s
A_MAX = 150.0              # cm/s^2
LOOKAHEAD = 12.0           # cm, pure-pursuit default


# --------------------------------------------------------------------------
# Bundle
# --------------------------------------------------------------------------
@dataclass(frozen=True)
class HardwareParams:
    """All physical constants in one place, so the sim and the firmware agree."""

    # arena
    arena_w: float = ARENA_W
    arena_h: float = ARENA_H
    obstacle_size: float = OBSTACLE_SIZE
    tape_half: float = TAPE_HALF
    forbidden: tuple[float, float, float, float] = FORBIDDEN
    start: tuple[float, float, float] = START
    goal: tuple[float, float, float] = GOAL

    # chassis
    robot_length: float = ROBOT_LENGTH
    robot_width: float = ROBOT_WIDTH
    mass_g: float = ROBOT_MASS_G
    wheel_radius: float = WHEEL_RADIUS
    wheel_base: float = WHEEL_BASE

    # drive train
    pwm_freq_hz: int = PWM_FREQ_HZ
    encoder_counts_per_wheel_rev: float = ENCODER_COUNTS_PER_WHEEL_REV
    drv_current_peak_a: float = DRV_CURRENT_PEAK_A

    # power
    vbatt_min: float = VBATT_MIN
    vbatt_max: float = VBATT_MAX

    # sensors
    tof_count: int = TOF_COUNT
    tof_range_max: float = TOF_RANGE_MAX
    tof_angles_deg: tuple[float, ...] = TOF_ANGLES_DEG
    line_offsets_cm: tuple[float, ...] = LINE_SENSOR_OFFSETS_CM

    # control limits
    v_max: float = V_MAX
    w_max: float = W_MAX
    a_max: float = A_MAX
    lookahead: float = LOOKAHEAD

    @property
    def counts_per_cm(self) -> float:
        """Encoder counts per cm of wheel travel (uses the measured value)."""
        import math

        circ = 2.0 * math.pi * self.wheel_radius
        return self.encoder_counts_per_wheel_rev / circ

    @property
    def diagonal(self) -> float:
        import math

        return math.hypot(self.arena_w, self.arena_h)


DEFAULT = HardwareParams()


if __name__ == "__main__":
    p = DEFAULT
    print("Micromouse hardware parameters")
    print(f"  arena           {p.arena_w:.0f} x {p.arena_h:.0f} cm")
    print(f"  obstacle        {p.obstacle_size:.0f} cm cube")
    print(f"  robot cap       {p.robot_length:.0f} x {p.robot_width:.0f} cm, {p.mass_g:.0f} g")
    print(f"  board           {BOARD_LENGTH_MM:.1f} x {BOARD_WIDTH_MM:.1f} mm")
    print(f"  wheel R / base  {p.wheel_radius:.1f} cm / {p.wheel_base:.1f} cm")
    print(f"  encoder         {p.encoder_counts_per_wheel_rev:.0f} counts/wheel-rev "
          f"= {p.counts_per_cm:.2f} counts/cm  (MEASURE)")
    print(f"  battery         {p.vbatt_min:.1f}-{p.vbatt_max:.1f} V {BATTERY}")
    print(f"  ToF             {p.tof_count}x {TOF_MODEL}, {p.tof_range_max:.0f} cm, "
          f"fan {p.tof_angles_deg}")
    print(f"  IMU             {IMU_MODEL}")
    print(f"  limits          v<={p.v_max:.0f} cm/s  w<={p.w_max:.1f} rad/s  "
          f"a<={p.a_max:.0f} cm/s^2")
