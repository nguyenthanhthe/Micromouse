"""Arena geometry and layout model for the UET Micromouse U-shaped field.

Coordinate system (from the official rule sheet, 04/10/2026):

    (0,0) bottom-left, X -> right, Y -> up, units = centimetres.
    Field = 180 x 120 cm, bounded by black tape laid on the floor.

    +-------------------------------------------------+  Y = 120
    |                  TOP BAND                       |
    |                                                 |
    |   LEFT LEG        [ FORBIDDEN ]      RIGHT LEG  |  Y = 60
    |   (start side)    [  CENTRAL  ]      (goal side)|
    |                   [   BLOCK   ]                 |
    +--- OPEN -----+    +-----------+    +--- OPEN ---+  Y = 0
                 START                 GOAL

The centre block [60,120] x [0,60] is the "CAM DI TAT" zone: driving through it
is scored as leaving the map, so it is treated as a wall.

The bottom edge is OPEN over the start leg (x in [0,60]) and the goal leg
(x in [120,180]); only the centre block closes the bottom edge.
"""

from __future__ import annotations

import json
import math
from dataclasses import dataclass, field, asdict
from pathlib import Path

# --------------------------------------------------------------------------
# Field constants (cm)
# --------------------------------------------------------------------------
ARENA_W = 180.0
ARENA_H = 120.0

# "CAM DI TAT" central block, (x0, y0, x1, y1).
FORBIDDEN = (60.0, 0.0, 120.0, 60.0)

# Black tape half-width. The body must keep clear of the tape, not just the
# nominal line, so this widens every boundary by TAPE_HALF.
TAPE_HALF = 1.5

# Start / goal openings: (x0, x1) at y = 0.
START_OPENING = (0.0, 60.0)
GOAL_OPENING = (120.0, 180.0)

START = (30.0, 0.0, 90.0)   # x, y, heading_deg (CCW from +X) -> facing up
GOAL = (150.0, 0.0, 270.0)  # facing down

OBSTACLE_SIZE = 10.0        # foam cube 10 x 10 x 10 cm

# Robot footprint limit from the rules: max 15 x 10 cm.
ROBOT_LENGTH = 15.0
ROBOT_WIDTH = 10.0


# --------------------------------------------------------------------------
# Geometry helpers
# --------------------------------------------------------------------------
def rect_from_center(cx: float, cy: float, size: float) -> tuple[float, float, float, float]:
    h = size / 2.0
    return (cx - h, cy - h, cx + h, cy + h)


def point_in_rect(x: float, y: float, r: tuple[float, float, float, float]) -> bool:
    x0, y0, x1, y1 = r
    return x0 <= x <= x1 and y0 <= y <= y1


def inflate_rect(r: tuple[float, float, float, float], m: float):
    x0, y0, x1, y1 = r
    return (x0 - m, y0 - m, x1 + m, y1 + m)


def inflate_segment(
    p0: tuple[float, float], p1: tuple[float, float], m: float
) -> tuple[float, float, float, float]:
    """Axis-aligned bounding rect of a segment inflated by m (used for tape walls)."""
    x0, y0 = min(p0[0], p1[0]) - m, min(p0[1], p1[1]) - m
    x1, y1 = max(p0[0], p1[0]) + m, max(p0[1], p1[1]) + m
    return (x0, y0, x1, y1)


def tape_walls() -> list[tuple[tuple[float, float], tuple[float, float]]]:
    """The taped boundary as a list of segments (the U outline + centre block).

    Left/top/right outer edges, the centre block, and the closed bottom-middle
    segment. The start and goal openings are deliberately left out.
    """
    fx0, fy0, fx1, fy1 = FORBIDDEN
    return [
        # outer boundary: left, top, right
        ((0.0, 0.0), (0.0, ARENA_H)),
        ((0.0, ARENA_H), (ARENA_W, ARENA_H)),
        ((ARENA_W, ARENA_H), (ARENA_W, 0.0)),
        # centre block (inner U)
        ((fx0, fy0), (fx0, fy1)),
        ((fx0, fy1), (fx1, fy1)),
        ((fx1, fy1), (fx1, fy0)),
        # bottom-middle closed segment (bottom edge of the centre block)
        ((fx0, fy0), (fx1, fy0)),
    ]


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


@dataclass
class Layout:
    """One concrete arena configuration.

    static_obstacles  - fixed for the whole session (present in both runs)
    random_obstacles  - drawn from candidate zones, run 2 only
    random_zones      - {"A": [(x,y), ...], "B": [...]} candidate positions
    """

    name: str = "layout"
    static_obstacles: list[Obstacle] = field(default_factory=list)
    random_obstacles: list[Obstacle] = field(default_factory=list)
    random_zones: dict[str, list[list[float]]] = field(default_factory=dict)

    # -- constructors -----------------------------------------------------
    @classmethod
    def from_dict(cls, d: dict) -> "Layout":
        return cls(
            name=d.get("name", "layout"),
            static_obstacles=[
                Obstacle(o["x"], o["y"], o.get("size", OBSTACLE_SIZE), "static")
                for o in d.get("static_obstacles", [])
            ],
            random_obstacles=[
                Obstacle(o["x"], o["y"], o.get("size", OBSTACLE_SIZE), "random")
                for o in d.get("random_obstacles", [])
            ],
            random_zones=d.get("random_zones", {}),
        )

    @classmethod
    def load(cls, path: str | Path) -> "Layout":
        return cls.from_dict(json.loads(Path(path).read_text(encoding="utf-8")))

    def to_dict(self) -> dict:
        d = {
            "name": self.name,
            "static_obstacles": [asdict(o) for o in self.static_obstacles],
            "random_zones": self.random_zones,
        }
        if self.random_obstacles:
            d["random_obstacles"] = [asdict(o) for o in self.random_obstacles]
        return d

    def save(self, path: str | Path) -> None:
        Path(path).write_text(
            json.dumps(self.to_dict(), indent=2, ensure_ascii=False), encoding="utf-8"
        )

    # -- queries ----------------------------------------------------------
    def obstacles(self, include_random: bool = True) -> list[Obstacle]:
        obs = list(self.static_obstacles)
        if include_random:
            obs += list(self.random_obstacles)
        return obs

    def sample_random(self, rng, zones: tuple[str, ...] = ("A", "B")) -> list[Obstacle]:
        """Draw one candidate from each requested zone.

        Rule (04/10/2026): the two random cubes are drawn only for run 2, after
        the car is locked; one cube goes in box A ("right-corner cell") and one
        in box B ("goal cell"). Each box holds 6 candidate positions, so the
        zones below are illustrative stand-ins for that draw.
        """
        out: list[Obstacle] = []
        for z in zones:
            cands = self.random_zones.get(z, [])
            if not cands:
                continue
            # accept both random.Random (randrange) and numpy Generator (integers)
            if hasattr(rng, "integers"):
                k = int(rng.integers(0, len(cands)))
            else:
                k = rng.randrange(len(cands))
            x, y = cands[k]
            out.append(Obstacle(x, y, OBSTACLE_SIZE, "random"))
        return out

    def with_random(self, rng, zones: tuple[str, ...] = ("A", "B")) -> "Layout":
        import copy

        c = copy.deepcopy(self)
        c.random_obstacles = c.sample_random(rng, zones)
        return c


# --------------------------------------------------------------------------
# Drivable-space test (analytic, no raster)
# --------------------------------------------------------------------------
def inside_corridor(x: float, y: float, margin: float = 0.0) -> bool:
    """True if (x, y) is inside the U corridor, keeping `margin` from the tape.

    The corridor is the field minus the inflated forbidden block minus the
    inflated outer boundary, with the start/goal openings left open.
    """
    # outer boundary
    if not (0.0 + margin <= x <= ARENA_W - margin):
        return False
    if y > ARENA_H - margin:
        return False
    # bottom edge: only open over start/goal legs
    if y < margin:
        in_start = START_OPENING[0] + margin <= x <= START_OPENING[1] - margin
        in_goal = GOAL_OPENING[0] + margin <= x <= GOAL_OPENING[1] - margin
        if not (in_start or in_goal):
            return False
    # forbidden centre block
    fx0, fy0, fx1, fy1 = FORBIDDEN
    if fx0 - margin <= x <= fx1 + margin and y <= fy1 + margin:
        return False
    return True


def corridor_free(x: float, y: float, margin: float = 0.0) -> bool:
    """Corridor test that also allows the two open ends of the U.

    Below y = 0 the field is open over the start leg (the car is placed behind
    the start line) and over the goal leg (the car must drive through the goal
    line). Everywhere else below y = 0 is off the map.
    """
    if y < 0.0:
        in_start = START_OPENING[0] <= x <= START_OPENING[1]
        in_goal = GOAL_OPENING[0] <= x <= GOAL_OPENING[1]
        return in_start or in_goal
    return inside_corridor(x, y, margin)


def heading_deg(dx: float, dy: float) -> float:
    return math.degrees(math.atan2(dy, dx))


if __name__ == "__main__":  # tiny self-check
    assert inside_corridor(30, 30, 2.0)
    assert inside_corridor(150, 30, 2.0)
    assert inside_corridor(90, 90, 2.0)
    assert not inside_corridor(90, 30, 2.0), "centre block must be blocked"
    assert not inside_corridor(90, 1.0, 2.0), "bottom-middle must be closed"
    print("arena.py self-check OK")
