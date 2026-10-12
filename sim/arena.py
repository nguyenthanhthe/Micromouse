"""Arena geometry, layout model and the "part" (vach chia phan) progress map.

Coordinate system (rule sheet 12/10/2026):

    (0,0) = bottom-left corner of the lane, X -> right, Y -> up, centimetres.
    The lane is a U made of five 60 cm floor tiles:

    +---------------+---------------+---------------+  Y = 120
    |    tile 2     |    tile 3     |    tile 4     |
    |  (corner, 3)  | (straight, 6) |  (corner, 3)  |
    +---------------+---------------+---------------+  Y = 60
    |    tile 1     |   FORBIDDEN   |    tile 5     |
    | (straight, 6) |  "cam di tat" | (straight, 6) |
    +-- start line -+---------------+-- goal line --+  Y = 0
          START                           GOAL

Black tape runs along the outside of every lane edge. It is a mark on the
floor, not a wall: range sensors cannot see it.
"""

from __future__ import annotations

import copy
import json
import math
from dataclasses import dataclass, field
from pathlib import Path

from . import params as P

ARENA_W = P.ARENA_W
ARENA_H = P.ARENA_H
FORBIDDEN = P.FORBIDDEN
TAPE_WIDTH = P.TAPE_WIDTH
OBSTACLE_SIZE = P.OBSTACLE_SIZE
ROBOT_LENGTH = P.ROBOT_LENGTH
ROBOT_WIDTH = P.ROBOT_WIDTH

# Start / goal openings: (x0, x1) at y = 0.
START_OPENING = (0.0, 60.0)
GOAL_OPENING = (120.0, 180.0)

# The car is placed wholly behind the start line; the team picks the lateral
# position. y is the axle, so the nose sits 0.7 cm short of the line.
START_Y = -(P.BODY_FRONT + 0.7)
START = (30.0, START_Y, 90.0)   # x, y, heading deg (facing up)
GOAL = (150.0, 0.0, 270.0)      # nominal; any x on the goal line counts

# How far the lane is treated as continuing below y = 0 in the two legs
# (staging area before the start line, run-off after the goal line).
LEG_RUNOFF = 40.0

OFFICIAL_LAYOUT = Path(__file__).resolve().parent / "layouts" / "official_2026-10-12.json"


# --------------------------------------------------------------------------
# Geometry helpers
# --------------------------------------------------------------------------
def rect_from_center(cx: float, cy: float, size: float) -> tuple[float, float, float, float]:
    h = size / 2.0
    return (cx - h, cy - h, cx + h, cy + h)


def inflate_rect(r: tuple[float, float, float, float], m: float):
    x0, y0, x1, y1 = r
    return (x0 - m, y0 - m, x1 + m, y1 + m)


def tape_walls() -> list[tuple[tuple[float, float], tuple[float, float]]]:
    """Lane edges that carry black tape (the U outline). Used for drawing."""
    fx0, fy0, fx1, fy1 = FORBIDDEN
    return [
        ((0.0, 0.0), (0.0, ARENA_H)),
        ((0.0, ARENA_H), (ARENA_W, ARENA_H)),
        ((ARENA_W, ARENA_H), (ARENA_W, 0.0)),
        ((fx0, fy0), (fx0, fy1)),
        ((fx0, fy1), (fx1, fy1)),
        ((fx1, fy1), (fx1, fy0)),
    ]


# The lane as a union of three rectangles (legs extended below y = 0).
_LANE_RECTS = (
    (0.0, -LEG_RUNOFF, 60.0, ARENA_H),
    (0.0, 60.0, ARENA_W, ARENA_H),
    (120.0, -LEG_RUNOFF, ARENA_W, ARENA_H),
)


def outside_dist(x: float, y: float) -> float:
    """Distance (cm) by which a floor point lies outside the lane; 0 if inside.

    0 < d <= TAPE_WIDTH means the point is on the black tape.
    """
    best = math.inf
    for x0, y0, x1, y1 in _LANE_RECTS:
        dx = max(x0 - x, 0.0, x - x1)
        dy = max(y0 - y, 0.0, y - y1)
        d = math.hypot(dx, dy)
        if d < best:
            best = d
            if d == 0.0:
                break
    return best


def on_tape(x: float, y: float) -> bool:
    d = outside_dist(x, y)
    return 0.0 < d <= TAPE_WIDTH


def inside_corridor(x: float, y: float, margin: float = 0.0) -> bool:
    """True if (x, y) is inside the U (y >= 0), keeping `margin` from the edges."""
    if not (margin <= x <= ARENA_W - margin) or y > ARENA_H - margin or y < 0.0:
        return False
    fx0, _, fx1, fy1 = FORBIDDEN
    return not (fx0 - margin < x < fx1 + margin and y < fy1 + margin)


def corridor_free(x: float, y: float, margin: float = 0.0) -> bool:
    """Lane test that also accepts the staging / run-off strips below y = 0."""
    if y < 0.0:
        return (START_OPENING[0] <= x <= START_OPENING[1]) or (GOAL_OPENING[0] <= x <= GOAL_OPENING[1])
    return inside_corridor(x, y, margin)


# --------------------------------------------------------------------------
# Parts ("vach chia phan", rule 4)
# --------------------------------------------------------------------------
def progress(x: float, y: float) -> float:
    """Continuous part coordinate of a floor point along the U.

    floor(progress) is the index (0..23) of the part the point lies in; the
    lines between parts are the integers. Below the start line it is negative,
    past the goal line it exceeds 24.

    Straight tiles: 6 parts of 10 cm, lines perpendicular to travel.
    Corner tiles: 3 parts, lines are rays from the inner corner of the U to the
    outer boundary. ASSUMED: the rays are 30 deg apart - the rule sheet only
    says "ke cheo tu goc trong chu U ra vach bien".
    """
    n_s, n_c = P.PARTS_STRAIGHT, P.PARTS_CORNER
    step = P.TILE / n_s
    if x < 60.0:
        if y < 60.0:                                   # tile 1, going up
            return y / step
        ang = math.degrees(math.atan2(y - 60.0, x - 60.0)) if (x, y) != (60.0, 60.0) else 180.0
        return n_s + (180.0 - ang) / (90.0 / n_c)      # tile 2
    if x < 120.0:                                      # tile 3, going right
        return n_s + n_c + (x - 60.0) / step
    if y >= 60.0:                                      # tile 4
        ang = math.degrees(math.atan2(y - 60.0, x - 120.0)) if (x, y) != (120.0, 60.0) else 90.0
        return 2 * n_s + n_c + (90.0 - ang) / (90.0 / n_c)
    return 2 * n_s + 2 * n_c + (60.0 - y) / step       # tile 5, going down


def part_lines() -> list[tuple[tuple[float, float], tuple[float, float]]]:
    """Segments of every part line, for drawing."""
    out = []
    for k in range(1, 7):                              # tile 1 / tile 5
        out.append(((0.0, 10.0 * k), (60.0, 10.0 * k)))
        out.append(((120.0, 60.0 - 10.0 * k), (180.0, 60.0 - 10.0 * k)))
    for k in range(0, 7):                              # tile 3
        out.append(((60.0 + 10.0 * k, 60.0), (60.0 + 10.0 * k, 120.0)))
    for cx, sign in ((60.0, -1.0), (120.0, 1.0)):      # corner rays
        for k in (1, 2):
            a = math.radians(30.0 * k)
            dx, dy = sign * math.cos(a), math.sin(a)
            t = min(60.0 / abs(dx), 60.0 / abs(dy))
            out.append(((cx, 60.0), (cx + dx * t, 60.0 + dy * t)))
    return out


# --------------------------------------------------------------------------
# Layout model
# --------------------------------------------------------------------------
@dataclass
class Obstacle:
    x: float
    y: float
    size: float = OBSTACLE_SIZE
    kind: str = "static"   # "static" | "random"

    @property
    def rect(self) -> tuple[float, float, float, float]:
        return rect_from_center(self.x, self.y, self.size)

    @property
    def part(self) -> int:
        return int(math.floor(progress(self.x, self.y)))


@dataclass
class Layout:
    """One arena configuration.

    static_obstacles   - the 17 fixed cubes (both runs)
    random_candidates  - the 4 marked spots the random cube can be drawn into
    random_obstacles   - the cube actually placed for this run (0 or 1)
    """

    name: str = "layout"
    static_obstacles: list[Obstacle] = field(default_factory=list)
    random_candidates: list[tuple[float, float]] = field(default_factory=list)
    random_obstacles: list[Obstacle] = field(default_factory=list)
    candidates_measured: bool = False

    @classmethod
    def from_dict(cls, d: dict) -> "Layout":
        return cls(
            name=d.get("name", "layout"),
            static_obstacles=[
                Obstacle(o["x"], o["y"], o.get("size", OBSTACLE_SIZE), "static")
                for o in d.get("static_obstacles", [])
            ],
            random_candidates=[(float(x), float(y)) for x, y in d.get("random_candidates", [])],
            random_obstacles=[
                Obstacle(o["x"], o["y"], o.get("size", OBSTACLE_SIZE), "random")
                for o in d.get("random_obstacles", [])
            ],
            candidates_measured=bool(d.get("random_candidates_measured", False)),
        )

    @classmethod
    def load(cls, path: str | Path) -> "Layout":
        return cls.from_dict(json.loads(Path(path).read_text(encoding="utf-8")))

    @classmethod
    def official(cls) -> "Layout":
        return cls.load(OFFICIAL_LAYOUT)

    def obstacles(self, include_random: bool = True) -> list[Obstacle]:
        obs = list(self.static_obstacles)
        if include_random:
            obs += list(self.random_obstacles)
        return obs

    def candidate(self, k: int) -> Obstacle:
        x, y = self.random_candidates[k]
        return Obstacle(x, y, OBSTACLE_SIZE, "random")

    def with_random(self, k: int | None) -> "Layout":
        """Copy of the layout with the random cube on candidate k (None = no cube)."""
        c = copy.deepcopy(self)
        c.random_obstacles = [] if k is None else [c.candidate(k)]
        return c

    def with_all_candidates(self) -> "Layout":
        """Copy with a cube on every candidate spot (worst-case planning)."""
        c = copy.deepcopy(self)
        c.random_obstacles = [c.candidate(k) for k in range(len(c.random_candidates))]
        return c


def heading_deg(dx: float, dy: float) -> float:
    return math.degrees(math.atan2(dy, dx))


if __name__ == "__main__":  # self-check
    assert inside_corridor(30, 30, 2.0) and inside_corridor(150, 30, 2.0) and inside_corridor(90, 90, 2.0)
    assert not inside_corridor(90, 30, 2.0), "centre block must be blocked"
    assert outside_dist(30, 30) == 0 and abs(outside_dist(-1.0, 30) - 1.0) < 1e-9
    assert on_tape(90, 59.0) and not on_tape(90, 50.0)
    for (x, y), want in (((30, 5), 0), ((30, 59), 5), ((5, 61), 6), ((59, 119), 8),
                         ((61, 90), 9), ((119, 90), 14), ((121, 119), 15),
                         ((179, 61), 17), ((150, 59), 18), ((150, 1), 23)):
        assert int(progress(x, y)) == want, (x, y, progress(x, y), want)
    lay = Layout.official()
    assert len(lay.static_obstacles) == P.N_STATIC and len(lay.random_candidates) == P.N_RANDOM_CANDIDATES
    per_tile = [0] * 5
    for ob in lay.static_obstacles:
        per_tile[(0 if ob.part < 6 else 1 if ob.part < 9 else 2 if ob.part < 15 else 3 if ob.part < 18 else 4)] += 1
    assert per_tile == [5, 3, 5, 1, 3], per_tile
    print("arena.py self-check OK  cubes per tile", per_tile,
          " parts", sorted(ob.part for ob in lay.static_obstacles))
