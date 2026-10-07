"""Sensor models: the 4-sensor VL53L0X chevron and floor line sensors.

The ToF fan is the one on the carrier: outer sensors at +/-45 deg, inner at
+/-15 deg, all looking forward. In this arena the ToF's job is obstacle
detection (10 cm foam cubes and the taped U boundary), not wall mapping.

Line sensors sit under the chassis and look straight down: black tape reads as
"dark", the floor as "light". They are the out-of-bounds guard the rules demand.
"""

from __future__ import annotations

import math

from . import arena as A

# (relative angle deg, label) -- chevron layout from TOF_SENSOR_ARRAY_SPECIFICATION
TOF_ANGLES = [(-45.0, "L_out"), (-15.0, "L_in"), (15.0, "R_in"), (45.0, "R_out")]
TOF_MAX_RANGE = 200.0


def _ray_rect(px, py, dx, dy, r) -> float | None:
    """Distance from (px,py) along unit (dx,dy) to axis-aligned rect, or None."""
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
    return tmin if tmin >= 0 else (tmax if tmax >= 0 else None)


def _ray_segment(px, py, dx, dy, p0, p1) -> float | None:
    """Distance along the ray to a segment (tape wall), or None."""
    x1, y1 = p0
    x2, y2 = p1
    ex, ey = x2 - x1, y2 - y1
    denom = dx * ey - dy * ex
    if abs(denom) < 1e-12:
        return None
    t = ((x1 - px) * ey - (y1 - py) * ex) / denom   # along ray
    u = ((x1 - px) * dy - (y1 - py) * dx) / denom   # along segment
    if t >= 0.0 and 0.0 <= u <= 1.0:
        return t
    return None


def tof_readings(pose, obstacles, max_range: float = TOF_MAX_RANGE) -> dict[str, float]:
    """Simulated range for each chevron sensor (cm, capped at max_range)."""
    out: dict[str, float] = {}
    rects = [ob.rect for ob in obstacles]
    walls = A.tape_walls()
    for ang, label in TOF_ANGLES:
        a = pose.th + math.radians(ang)
        dx, dy = math.cos(a), math.sin(a)
        best = max_range
        for r in rects:
            t = _ray_rect(pose.x, pose.y, dx, dy, r)
            if t is not None and 0.0 <= t < best:
                best = t
        for p0, p1 in walls:
            t = _ray_segment(pose.x, pose.y, dx, dy, p0, p1)
            if t is not None and 0.0 <= t < best:
                best = t
        out[label] = best
    return out


# --------------------------------------------------------------------------
# Line / tape sensing
# --------------------------------------------------------------------------
def on_tape(x: float, y: float, tol: float = A.TAPE_HALF) -> bool:
    """True if the floor point (x, y) lies on the black tape (a boundary line).

    This is purely geometric: the distance to the nearest tape segment. It must
    NOT shortcut to True for every point outside the corridor, otherwise a robot
    that has driven off the map reads as "on tape" and never trips the
    out-of-bounds check.
    """
    for p0, p1 in A.tape_walls():
        if _dist_point_segment(x, y, p0, p1) <= tol:
            return True
    return False


def outside_map(x: float, y: float) -> bool:
    """True if (x, y) is beyond the taped boundary (robot has left the map).

    Inside the corridor is safe. Just outside but still within the tape band is
    forgiven (the rules only fault a wheel that is *fully* clear). Anything
    further out is off the map.
    """
    if A.corridor_free(x, y):
        return False
    return not on_tape(x, y)


def _dist_point_segment(px, py, p0, p1) -> float:
    x1, y1 = p0
    x2, y2 = p1
    ex, ey = x2 - x1, y2 - y1
    L2 = ex * ex + ey * ey
    if L2 < 1e-12:
        return math.dist((px, py), p0)
    t = max(0.0, min(1.0, ((px - x1) * ex + (py - y1) * ey) / L2))
    return math.dist((px, py), (x1 + t * ex, y1 + t * ey))


def line_sensors(pose, offsets: tuple[float, ...] = (-4.0, 0.0, 4.0)) -> list[bool]:
    """Read the downward line sensors: True = on black tape.

    Offsets are lateral positions (cm) across the chassis at the front axle.
    """
    c, s = math.cos(pose.th), math.sin(pose.th)
    res = []
    for o in offsets:
        # lateral offset is perpendicular to heading
        px = pose.x + (-o) * s
        py = pose.y + (o) * c
        res.append(on_tape(px, py))
    return res
