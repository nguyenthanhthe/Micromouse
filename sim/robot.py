"""Differential-drive robot model and a Pure-Pursuit path tracker.

Kinematics (same as the firmware):
    v = R (w_R + w_L) / 2
    w = R (w_R - w_L) / L
    x' = x + v cos(th) dt ;  y' = y + v sin(th) dt ;  th' = th + w dt

The tracker follows the smoothed waypoint list; it is the same controller the
STM32 will run in run 2, so the simulator predicts real corner-cutting.
"""

from __future__ import annotations

import math
from dataclasses import dataclass, field

# Chassis parameters from the design docs.
WHEEL_RADIUS = 1.6      # cm (32 mm wheel)
WHEEL_BASE = 7.2        # cm (72 mm track)


@dataclass
class Pose:
    x: float
    y: float
    th: float  # radians, CCW from +X


@dataclass
class Robot:
    pose: Pose
    v_max: float = 45.0        # cm/s cruise
    w_max: float = 4.0         # rad/s
    a_max: float = 150.0       # cm/s^2
    lookahead: float = 12.0    # pure-pursuit lookahead, cm
    v: float = 0.0
    w: float = 0.0
    trail: list[tuple[float, float]] = field(default_factory=list)

    # -- geometry ---------------------------------------------------------
    def corners(self) -> list[tuple[float, float]]:
        from .arena import ROBOT_LENGTH, ROBOT_WIDTH

        hl, hw = ROBOT_LENGTH / 2.0, ROBOT_WIDTH / 2.0
        c, s = math.cos(self.pose.th), math.sin(self.pose.th)
        pts = [(-hl, -hw), (hl, -hw), (hl, hw), (-hl, hw)]
        return [(self.pose.x + px * c - py * s, self.pose.y + px * s + py * c) for px, py in pts]

    # -- pure pursuit -----------------------------------------------------
    def _target(self, path: list[tuple[float, float]], i: int) -> tuple[int, tuple[float, float]]:
        """Advance along the path until the lookahead circle is reached."""
        px, py = self.pose.x, self.pose.y
        n = len(path)
        while i < n - 1 and math.dist((px, py), path[i]) < self.lookahead:
            i += 1
        return i, path[min(i, n - 1)]

    def step(self, path: list[tuple[float, float]], i: int, dt: float = 0.02):
        """One control step. Returns (new_path_index, distance_to_goal, done)."""
        i, (tx, ty) = self._target(path, i)
        dx, dy = tx - self.pose.x, ty - self.pose.y
        dist_goal = math.dist((self.pose.x, self.pose.y), path[-1])

        # heading error to the lookahead point
        alpha = math.atan2(dy, dx) - self.pose.th
        alpha = math.atan2(math.sin(alpha), math.cos(alpha))
        ld = max(1e-3, math.hypot(dx, dy))

        v_des = self.v_max * max(0.15, 1.0 - abs(alpha) / math.pi)
        w_des = 2.0 * v_des * math.sin(alpha) / ld
        v_des = min(v_des, self.v_max)
        w_des = max(-self.w_max, min(self.w_max, w_des))

        # rate-limit linear accel
        dv = v_des - self.v
        dv = max(-self.a_max * dt, min(self.a_max * dt, dv))
        self.v += dv
        self.w = w_des

        self.pose.x += self.v * math.cos(self.pose.th) * dt
        self.pose.y += self.v * math.sin(self.pose.th) * dt
        self.pose.th += self.w * dt
        self.pose.th = math.atan2(math.sin(self.pose.th), math.cos(self.pose.th))
        self.trail.append((self.pose.x, self.pose.y))

        done = dist_goal < 2.0
        return i, dist_goal, done


def follow(
    path: list[tuple[float, float]],
    start_pose: Pose,
    dt: float = 0.02,
    v_max: float = 45.0,
    lookahead: float = 12.0,
    timeout: float = 120.0,
):
    """Simulate the robot tracking `path`. Returns (robot, elapsed, reached)."""
    if not path:
        raise ValueError("cannot follow an empty path")
    r = Robot(pose=start_pose, v_max=v_max, lookahead=lookahead)
    r.trail = [(start_pose.x, start_pose.y)]
    i = 0
    t = 0.0
    while t < timeout:
        i, _, done = r.step(path, i, dt)
        t += dt
        if done:
            return r, t, True
    return r, t, False
