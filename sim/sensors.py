"""Sensor models: the 4 x VL53L0X fan and the 2 x ITR1502SR40A floor sensors.

Mount poses come from the PCB (`params.TOF_MOUNTS`, `params.LINE_SENSORS`),
not from a nominal drawing.

* ToF sees foam cubes only. The lane boundary is tape on the floor, so it never
  returns a range - the arena has no walls.
* ITR1502 looks straight down: black tape reads "dark". It is the only sensor
  that knows where the lane edge is.
"""

from __future__ import annotations

import math

from . import arena as A
from . import params as P

TOF_LABELS = tuple(m[0] for m in P.TOF_MOUNTS)
TOF_ANGLES = [(m[3], m[0]) for m in P.TOF_MOUNTS]   # (deg, label), legacy shape
TOF_MAX_RANGE = P.TOF_RANGE_MAX

# A VL53L0X reports the nearest strong return inside its cone. The outer edge
# of the cone carries little signal, so only the central part is sampled.
_CONE_RAYS = (-10.0, -5.0, 0.0, 5.0, 10.0)
CONE_CORE = (-5.0, 0.0, 5.0)                                   # squarely inside the cone
CONE_WIDE = (-17.0, -12.5, -8.0, -4.0, 0.0, 4.0, 8.0, 12.5, 17.0)   # cone + pose slack


def _ray_rect(px, py, dx, dy, r) -> float | None:
    """Distance from (px,py) along unit (dx,dy) to an axis-aligned rect, or None."""
    x0, y0, x1, y1 = r
    tmin, tmax = 0.0, math.inf
    for p, d, lo, hi in ((px, dx, x0, x1), (py, dy, y0, y1)):
        if abs(d) < 1e-12:
            if p < lo or p > hi:
                return None
        else:
            t1, t2 = (lo - p) / d, (hi - p) / d
            if t1 > t2:
                t1, t2 = t2, t1
            tmin = max(tmin, t1)
            tmax = min(tmax, t2)
            if tmin > tmax:
                return None
    return tmin


def sensor_pose(pose, mount) -> tuple[float, float, float]:
    """World (x, y, heading) of one ToF sensor for a robot pose."""
    _, mx, my, mdeg = mount
    c, s = math.cos(pose.th), math.sin(pose.th)
    return (pose.x + mx * c - my * s, pose.y + mx * s + my * c, pose.th + math.radians(mdeg))


def tof_readings(pose, obstacles, max_range: float = P.TOF_RANGE_EFFECTIVE, rng=None,
                 rays: tuple[float, ...] = _CONE_RAYS) -> dict[str, float]:
    """Range per sensor (cm). `max_range` is returned when nothing is seen.

    With `rng` (random.Random) the reading carries range-proportional noise.
    `rays` are the angles (deg, about the sensor axis) sampled inside the cone.
    """
    rects = [ob.rect for ob in obstacles]
    out: dict[str, float] = {}
    for mount in P.TOF_MOUNTS:
        sx, sy, sa = sensor_pose(pose, mount)
        # cheap reject: only cubes that could be in range at all
        near = [r for r in rects
                if abs((r[0] + r[2]) * 0.5 - sx) < max_range + 8.0 and abs((r[1] + r[3]) * 0.5 - sy) < max_range + 8.0]
        best = max_range
        for off in rays:
            a = sa + math.radians(off)
            dx, dy = math.cos(a), math.sin(a)
            for r in near:
                t = _ray_rect(sx, sy, dx, dy, r)
                if t is not None and t < best:
                    best = t
        if rng is not None and best < max_range:
            best = max(0.0, best + rng.gauss(0.0, max(P.TOF_NOISE_MIN, P.TOF_NOISE_FRAC * best)))
        out[mount[0]] = min(best, max_range)
    return out


def line_sensors(pose) -> list[bool]:
    """ITR1502SR40A states, left then right: True = over black tape (masked by P.LINE_ENABLED)."""
    c, s = math.cos(pose.th), math.sin(pose.th)
    return [en and A.on_tape(pose.x + lx * c - ly * s, pose.y + lx * s + ly * c)
            for (_, lx, ly), en in zip(P.LINE_SENSORS, P.LINE_ENABLED)]


def outside_map(x: float, y: float) -> bool:
    """True if a floor point is beyond the tape (fully off the map)."""
    return A.outside_dist(x, y) > A.TAPE_WIDTH
