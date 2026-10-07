"""Occupancy grid built from an arena Layout.

This replaces the classic micromouse "wall maze" with an occupancy grid:
  * free  - inside the U corridor, clear of the tape
  * blocked - outside the corridor, the forbidden centre block, or inside an
    obstacle inflated by the robot radius

Obstacle inflation is what guarantees the planned path is collision-free for a
finite-size robot: if the robot centre stays outside every inflated obstacle,
the body cannot touch the real one.
"""

from __future__ import annotations

import math
from dataclasses import dataclass

import numpy as np

from . import arena as A


@dataclass
class OccupancyGrid:
    res: float = 2.0            # cell size, cm
    robot_radius: float = 7.5   # inflation margin (half of the 15 cm body length)
    extra_margin: float = 1.0   # safety pad on top of the robot radius

    def __post_init__(self) -> None:
        self.nx = int(round(A.ARENA_W / self.res))
        self.ny = int(round(A.ARENA_H / self.res))
        self.blocked = np.zeros((self.nx, self.ny), dtype=bool)

    # -- index <-> world --------------------------------------------------
    def center(self, i: int, j: int) -> tuple[float, float]:
        return ((i + 0.5) * self.res, (j + 0.5) * self.res)

    def idx(self, x: float, y: float) -> tuple[int, int] | None:
        i = int(x // self.res)
        j = int(y // self.res)
        if 0 <= i < self.nx and 0 <= j < self.ny:
            return i, j
        return None

    # -- rasterisation ----------------------------------------------------
    @property
    def margin(self) -> float:
        return self.robot_radius + self.extra_margin

    def build(self, layout: A.Layout, include_random: bool = True) -> "OccupancyGrid":
        """Rasterise the corridor and inflate every obstacle."""
        m = self.margin
        xs = (np.arange(self.nx) + 0.5) * self.res
        ys = (np.arange(self.ny) + 0.5) * self.res
        XX, YY = np.meshgrid(xs, ys, indexing="ij")

        # 1) corridor test (vectorised form of arena.inside_corridor)
        free = (XX >= m) & (XX <= A.ARENA_W - m) & (YY <= A.ARENA_H - m)
        # bottom edge open only over the start/goal legs
        bottom = YY < m
        in_start = (XX >= A.START_OPENING[0] + m) & (XX <= A.START_OPENING[1] - m)
        in_goal = (XX >= A.GOAL_OPENING[0] + m) & (XX <= A.GOAL_OPENING[1] - m)
        free &= (~bottom) | in_start | in_goal
        # forbidden centre block
        fx0, fy0, fx1, fy1 = A.FORBIDDEN
        in_block = (XX >= fx0 - m) & (XX <= fx1 + m) & (YY <= fy1 + m)
        free &= ~in_block

        blocked = ~free

        # 2) inflate obstacles
        for ob in layout.obstacles(include_random=include_random):
            x0, y0, x1, y1 = A.inflate_rect(ob.rect, m)
            blocked |= (XX >= x0) & (XX <= x1) & (YY >= y0) & (YY <= y1)

        self.blocked = blocked
        return self

    # -- free-cell access -------------------------------------------------
    def is_free(self, i: int, j: int) -> bool:
        return 0 <= i < self.nx and 0 <= j < self.ny and not self.blocked[i, j]

    def nearest_free(self, x: float, y: float, max_ring: int = 30) -> tuple[int, int] | None:
        c = self.idx(x, y)
        if c is None:
            return None
        if self.is_free(*c):
            return c
        ci, cj = c
        for r in range(1, max_ring + 1):
            for di in range(-r, r + 1):
                for dj in (-r, r):
                    if self.is_free(ci + di, cj + dj):
                        return ci + di, cj + dj
            for dj in range(-r + 1, r):
                for di in (-r, r):
                    if self.is_free(ci + di, cj + dj):
                        return ci + di, cj + dj
        return None

    def add_obstacle(self, ob: A.Obstacle) -> None:
        """Incrementally block one obstacle (used when a random cube is spotted)."""
        m = self.margin
        x0, y0, x1, y1 = A.inflate_rect(ob.rect, m)
        i0 = max(0, int(x0 // self.res))
        i1 = min(self.nx - 1, int(x1 // self.res))
        j0 = max(0, int(y0 // self.res))
        j1 = min(self.ny - 1, int(y1 // self.res))
        self.blocked[i0 : i1 + 1, j0 : j1 + 1] = True

    # -- diagnostics ------------------------------------------------------
    def free_ratio(self) -> float:
        return float((~self.blocked).mean())

    def as_image(self) -> np.ndarray:
        """Return a (ny, nx) image for plotting, origin at bottom-left."""
        return (~self.blocked).T.astype(float)
