"""Differential-drive robot with N20 motor limits and a Pure-Pursuit tracker.

Two poses are kept apart on purpose:

    true - where the chassis really is (used for collisions, tape, scoring)
    est  - what the firmware believes (encoders + gyro); the tracker steers on
           this one

They start equal and drift apart through wheel-radius error, gyro scale/bias
and how accurately the car was placed on the start line. That gap, not the
planner, is what decides whether a 9 cm car fits through an 18 cm gap after
four metres of dead reckoning.
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field

from . import params as P


@dataclass
class Pose:
    x: float
    y: float
    th: float  # radians, CCW from +X

    def copy(self) -> "Pose":
        return Pose(self.x, self.y, self.th)


@dataclass(frozen=True)
class Errors:
    """Dead-reckoning error sources for one run (all zero = ideal robot)."""

    wheel_l: float = 0.0       # relative wheel-radius error, left
    wheel_r: float = 0.0
    gyro_scale: float = 0.0    # relative gyro gain error
    gyro_bias: float = 0.0     # rad/s
    place_x: float = 0.0       # cm, lateral placement error on the start line
    place_th: float = 0.0      # rad, heading placement error

    @classmethod
    def sample(cls, rng, scale: float = 1.0) -> "Errors":
        g = lambda s: rng.gauss(0.0, s * scale)
        return cls(g(0.01), g(0.01), g(0.01), g(math.radians(0.05)), g(0.5), g(math.radians(1.5)))


def body_corners(pose: Pose, p: P.HardwareParams = P.DEFAULT) -> list[tuple[float, float]]:
    """Corners of the chassis rectangle (axle-centred frame), CCW."""
    c, s = math.cos(pose.th), math.sin(pose.th)
    hw = p.body_half_width
    pts = ((-p.body_rear, -hw), (p.body_front, -hw), (p.body_front, hw), (-p.body_rear, hw))
    return [(pose.x + px * c - py * s, pose.y + px * s + py * c) for px, py in pts]


def wheel_points(pose: Pose, p: P.HardwareParams = P.DEFAULT) -> list[tuple[float, float]]:
    """Floor contact points: left wheel, right wheel, ball caster."""
    c, s = math.cos(pose.th), math.sin(pose.th)
    h = p.wheel_base / 2.0
    pts = ((0.0, h), (0.0, -h), (p.caster_x, 0.0))
    return [(pose.x + px * c - py * s, pose.y + px * s + py * c) for px, py in pts]


@dataclass
class Robot:
    true: Pose
    est: Pose
    p: P.HardwareParams = P.DEFAULT
    err: Errors = Errors()
    v_cruise: float = P.V_CRUISE
    v_cmd: float = 0.0         # ramped linear speed command
    vl: float = 0.0            # wheel rim speeds as the encoders see them
    vr: float = 0.0
    i: int = 0                 # index of the closest path point
    saturated: int = 0         # control steps where a wheel hit the motor limit
    trail: list[tuple[float, float]] = field(default_factory=list)

    @classmethod
    def at_start(cls, x: float, y: float, th: float, p: P.HardwareParams = P.DEFAULT,
                 err: Errors = Errors(), v_cruise: float = P.V_CRUISE) -> "Robot":
        est = Pose(x, y, th)
        true = Pose(x + err.place_x, y, th + err.place_th)
        return cls(true=true, est=est, p=p, err=err, v_cruise=v_cruise, trail=[(true.x, true.y)])

    # -- tracker -----------------------------------------------------------
    def _target(self, path: list[tuple[float, float]]) -> tuple[float, float]:
        ex, ey = self.est.x, self.est.y
        n = len(path)
        # Nearest point in a forward window, like the firmware's path_project():
        # a greedy walk would stay pinned at a local minimum, e.g. the hook of a
        # re-plan whose first free cell lies behind the car.
        i = min(range(self.i, min(self.i + 25, n)), key=lambda k: math.dist((ex, ey), path[k]))
        self.i = i
        j = i
        while j < n - 1 and math.dist((ex, ey), path[j]) < self.p.lookahead:
            j += 1
        return path[j]

    def step(self, path: list[tuple[float, float]], dt: float, v_cap: float | None = None,
             w_bias: float = 0.0) -> None:
        """One control + physics step along `path` (points ~1 cm apart).

        v_cap limits the speed (hold / caution); w_bias is added to the turn
        rate (line-guard correction).
        """
        p = self.p
        tx, ty = self._target(path)
        dx, dy = tx - self.est.x, ty - self.est.y
        ld = max(1e-3, math.hypot(dx, dy))
        alpha = math.atan2(dy, dx) - self.est.th
        alpha = math.atan2(math.sin(alpha), math.cos(alpha))

        v_lim = self.v_cruise if v_cap is None else min(self.v_cruise, v_cap)
        if abs(alpha) > P.PIVOT_HEADING_ERR:           # turn in place first
            v_des, w = 0.0, math.copysign(P.PIVOT_OMEGA, alpha)
        else:
            kappa = 2.0 * math.sin(alpha) / ld
            v_des = min(v_lim, math.sqrt(p.a_lat / max(abs(kappa), 1e-6)))
            w = None

        rate = p.a_accel if v_des > self.v_cmd else p.a_decel
        self.v_cmd += max(-rate * dt, min(rate * dt, v_des - self.v_cmd))
        if w is None:
            w = self.v_cmd * kappa
        w = max(-p.w_max, min(p.w_max, w + w_bias))

        # wheel targets, limited by what a 500 rpm N20 can hold under load
        half = p.wheel_base / 2.0
        wl, wr = self.v_cmd - w * half, self.v_cmd + w * half
        peak = max(abs(wl), abs(wr))
        if peak > p.wheel_v_max:
            wl, wr = wl * p.wheel_v_max / peak, wr * p.wheel_v_max / peak
            self.saturated += 1
        k = min(1.0, dt / p.motor_tau)
        self.vl += (wl - self.vl) * k
        self.vr += (wr - self.vr) * k

        # truth: the wheels are not exactly the radius the firmware assumes
        tl, tr = self.vl * (1.0 + self.err.wheel_l), self.vr * (1.0 + self.err.wheel_r)
        v_t, w_t = (tl + tr) / 2.0, (tr - tl) / p.wheel_base
        self.true.x += v_t * math.cos(self.true.th) * dt
        self.true.y += v_t * math.sin(self.true.th) * dt
        self.true.th += w_t * dt

        # belief: distance from the encoders, heading from the gyro
        v_e = (self.vl + self.vr) / 2.0
        w_e = w_t * (1.0 + self.err.gyro_scale) + self.err.gyro_bias
        self.est.x += v_e * math.cos(self.est.th) * dt
        self.est.y += v_e * math.sin(self.est.th) * dt
        self.est.th += w_e * dt
        self.trail.append((self.true.x, self.true.y))

    @property
    def speed(self) -> float:
        return (self.vl + self.vr) / 2.0
