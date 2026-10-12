"""Referee: scores a run exactly as the rule sheet of 12/10/2026 does.

    + 10  per static cube in a part the WHOLE car has left (rule 4)
    + 15  for the random cube, same condition
    + 40  whole car across the goal line
    + (240 - t) / 6   speed bonus, only when it reaches the goal
    + 10  clean run: reached the goal, no fault, no adjustment
    -  5  each time a wheel (or the caster) is fully beyond the black tape
    -  5  cube knocked off its mark - and that cube no longer scores
    - 10  each "chinh xe"; mandatory once the whole car is off the map
    total is floored at 0
"""

from __future__ import annotations

import math

from . import arena as A
from . import params as P
from .robot import Pose, body_corners, wheel_points

_PENETRATION_TOL = 0.3   # cm; lighter contact is a touch that leaves the cube on its mark


def _overlap_depth(corners: list[tuple[float, float]], rect) -> float:
    """Penetration depth of a convex quad into an axis-aligned rect (SAT); 0 if apart."""
    x0, y0, x1, y1 = rect
    rc = ((x0, y0), (x1, y0), (x1, y1), (x0, y1))
    ex, ey = corners[1][0] - corners[0][0], corners[1][1] - corners[0][1]
    n = math.hypot(ex, ey) or 1.0
    ux, uy = ex / n, ey / n
    depth = math.inf
    for ax, ay in ((1.0, 0.0), (0.0, 1.0), (ux, uy), (-uy, ux)):
        a = [px * ax + py * ay for px, py in corners]
        b = [px * ax + py * ay for px, py in rc]
        d = min(max(a), max(b)) - max(min(a), min(b))
        if d <= 0.0:
            return 0.0
        depth = min(depth, d)
    return depth


class Scorer:
    def __init__(self, layout: A.Layout, p: P.HardwareParams = P.DEFAULT) -> None:
        self.p = p
        self.cubes = layout.obstacles(include_random=True)
        self.parts = [ob.part for ob in self.cubes]
        self.progress = -1.0            # furthest part line the whole car has crossed
        self.displaced: set[int] = set()
        self.wheel_out = [False, False, False]
        self.wheel_faults = 0
        self.adjusts = 0
        self.finished = False
        self.finish_time: float | None = None
        self.off_map = False
        self.min_clearance = math.inf   # smallest body-to-cube gap seen (cm)
        self.events: list[str] = []

    # -- per step ----------------------------------------------------------
    def update(self, pose: Pose, t: float) -> None:
        if self.finished or self.off_map:
            return
        corners = body_corners(pose, self.p)

        for k, ob in enumerate(self.cubes):
            if abs(ob.x - pose.x) > 16.0 or abs(ob.y - pose.y) > 16.0:
                continue
            depth = _overlap_depth(corners, ob.rect)
            if depth > _PENETRATION_TOL and k not in self.displaced:
                self.displaced.add(k)
                self.events.append(f"t={t:5.1f}s xô lệch khối ({ob.x:.0f},{ob.y:.0f}) -5")
            if depth == 0.0:
                self.min_clearance = min(self.min_clearance, _gap(corners, ob.rect))
            else:
                self.min_clearance = min(self.min_clearance, -depth)

        # "ca xe qua vach": the trailing corner decides
        m = min(A.progress(x, y) for x, y in corners)
        if self.progress < m < self.progress + 3.0:
            self.progress = m

        limit = A.TAPE_WIDTH + self.p.wheel_width / 2.0
        for w, (x, y) in enumerate(wheel_points(pose, self.p)):
            out = A.outside_dist(x, y) > limit
            if out and not self.wheel_out[w]:
                self.wheel_faults += 1
                self.events.append(f"t={t:5.1f}s {('bánh trái', 'bánh phải', 'bi đỡ')[w]} ra hẳn ngoài vạch -5")
            self.wheel_out[w] = out

        if self.progress >= P.N_PARTS:
            self.finished, self.finish_time = True, t
            self.events.append(f"t={t:5.1f}s cả xe qua vạch đích")
        elif all(A.outside_dist(x, y) > A.TAPE_WIDTH for x, y in corners):
            self.off_map = True
            self.adjusts += 1
            self.events.append(f"t={t:5.1f}s cả xe ra khỏi map -> bắt buộc chỉnh xe -10")

    # -- result ------------------------------------------------------------
    @property
    def parts_cleared(self) -> int:
        return max(0, min(P.N_PARTS, int(math.floor(self.progress + 1e-9))))

    def result(self) -> dict:
        cleared = self.parts_cleared
        cubes = 0.0
        n_pass = 0
        for k, ob in enumerate(self.cubes):
            if self.parts[k] < cleared and k not in self.displaced:
                cubes += P.SCORE_RANDOM if ob.kind == "random" else P.SCORE_STATIC
                n_pass += 1
        goal = P.SCORE_GOAL if self.finished else 0.0
        speed = max(0.0, (P.SPEED_T_MAX - self.finish_time) / P.SPEED_DIV) if self.finished else 0.0
        faults = self.wheel_faults + len(self.displaced)
        clean = P.SCORE_CLEAN if (self.finished and faults == 0 and self.adjusts == 0) else 0.0
        penalty = (P.PEN_WHEEL_OUT * self.wheel_faults + P.PEN_DISPLACE * len(self.displaced)
                   + P.PEN_ADJUST * self.adjusts)
        return {
            "score": max(0.0, cubes + goal + speed + clean - penalty),
            "cubes": cubes, "cubes_passed": n_pass, "n_cubes": len(self.cubes),
            "goal": goal, "speed": speed, "clean": clean, "penalty": penalty,
            "finished": self.finished, "time": self.finish_time,
            "parts_cleared": cleared, "wheel_faults": self.wheel_faults,
            "displaced": len(self.displaced), "adjusts": self.adjusts,
            "min_clearance": self.min_clearance, "events": list(self.events),
        }


def _gap(corners, rect) -> float:
    """Distance between a convex quad and an axis-aligned rect that do not overlap."""
    x0, y0, x1, y1 = rect
    rc = ((x0, y0), (x1, y0), (x1, y1), (x0, y1))
    best = math.inf
    for pts, poly in ((corners, rc), (rc, corners)):
        for px, py in pts:
            for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
                ex, ey = bx - ax, by - ay
                t = max(0.0, min(1.0, ((px - ax) * ex + (py - ay) * ey) / (ex * ex + ey * ey)))
                best = min(best, math.hypot(px - ax - t * ex, py - ay - t * ey))
    return best


def max_score(layout: A.Layout, t: float) -> float:
    """Best possible total for a clean finish in t seconds with the random cube placed."""
    return (P.SCORE_STATIC * len(layout.static_obstacles) + P.SCORE_RANDOM * P.N_RANDOM
            + P.SCORE_GOAL + P.SCORE_CLEAN + max(0.0, (P.SPEED_T_MAX - t) / P.SPEED_DIV))
