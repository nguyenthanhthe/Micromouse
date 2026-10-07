"""Grid planners: floodfill (distance field), A*, and path smoothing.

Floodfill here means a Dijkstra distance field propagated from the goal cell
over free cells. It is the same algorithm family as the classic micromouse
floodfill, only the graph changed: instead of "cells joined by open walls", the
graph is "grid cells joined to free 8-neighbours". Re-running it after a new
obstacle appears is O(free cells) and cheap enough to do on the STM32 or on the
laptop mid-run.
"""

from __future__ import annotations

import heapq
import math

import numpy as np

from .grid import OccupancyGrid

SQRT2 = math.sqrt(2.0)
# 8-connected neighbourhood: (di, dj, cost)
NEIGH8 = [
    (1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0),
    (1, 1, SQRT2), (1, -1, SQRT2), (-1, 1, SQRT2), (-1, -1, SQRT2),
]


def floodfill(grid: OccupancyGrid, goal_ij: tuple[int, int]) -> np.ndarray:
    """Dijkstra distance field from `goal_ij`. Blocked cells stay +inf."""
    dist = np.full((grid.nx, grid.ny), np.inf, dtype=np.float64)
    gi, gj = goal_ij
    if not grid.is_free(gi, gj):
        return dist
    dist[gi, gj] = 0.0
    pq = [(0.0, gi, gj)]
    while pq:
        d, i, j = heapq.heappop(pq)
        if d > dist[i, j] + 1e-12:
            continue
        for di, dj, c in NEIGH8:
            ni, nj = i + di, j + dj
            if not grid.is_free(ni, nj):
                continue
            nd = d + c
            if nd < dist[ni, nj] - 1e-12:
                dist[ni, nj] = nd
                heapq.heappush(pq, (nd, ni, nj))
    return dist


def _h(i: int, j: int, gi: int, gj: int) -> float:
    di, dj = abs(i - gi), abs(j - gj)
    return (di + dj) + (SQRT2 - 2.0) * min(di, dj)   # octile distance


def astar(grid: OccupancyGrid, start_ij: tuple[int, int], goal_ij: tuple[int, int]) -> np.ndarray:
    """A* distance field from the goal (same shape as floodfill, goal-directed)."""
    dist = np.full((grid.nx, grid.ny), np.inf, dtype=np.float64)
    si, sj = start_ij
    gi, gj = goal_ij
    if not grid.is_free(si, sj) or not grid.is_free(gi, gj):
        return dist
    dist[si, sj] = 0.0
    pq = [(_h(si, sj, gi, gj), 0.0, si, sj)]
    while pq:
        _, d, i, j = heapq.heappop(pq)
        if d > dist[i, j] + 1e-12:
            continue
        if (i, j) == (gi, gj):
            break
        for di, dj, c in NEIGH8:
            ni, nj = i + di, j + dj
            if not grid.is_free(ni, nj):
                continue
            nd = d + c
            if nd < dist[ni, nj] - 1e-12:
                dist[ni, nj] = nd
                heapq.heappush(pq, (nd + _h(ni, nj, gi, gj), nd, ni, nj))
    return dist


def descend(grid: OccupancyGrid, dist: np.ndarray, start_ij: tuple[int, int]) -> list[tuple[float, float]]:
    """Walk downhill on a distance field from `start_ij` to the zero cell.

    Returns a list of world-coordinate points (cm). Empty if unreachable.
    """
    i, j = start_ij
    if not np.isfinite(dist[i, j]):
        return []
    path_ij = [(i, j)]
    guard = grid.nx * grid.ny
    while dist[i, j] > 1e-9 and guard > 0:
        guard -= 1
        best = None
        for di, dj, _ in NEIGH8:
            ni, nj = i + di, j + dj
            if not grid.is_free(ni, nj):
                continue
            if dist[ni, nj] < dist[i, j] - 1e-9:
                if best is None or dist[ni, nj] < dist[best[0], best[1]]:
                    best = (ni, nj)
        if best is None:
            break
        i, j = best
        path_ij.append((i, j))
    return [grid.center(i, j) for i, j in path_ij]


# --------------------------------------------------------------------------
# Smoothing
# --------------------------------------------------------------------------
def _seg_clear(grid: OccupancyGrid, a: tuple[float, float], b: tuple[float, float]) -> bool:
    """True if the straight segment a->b never enters a blocked cell."""
    ax, ay = a
    bx, by = b
    n = max(2, int(math.hypot(bx - ax, by - ay) / (grid.res * 0.5)))
    for k in range(n + 1):
        t = k / n
        x = ax + (bx - ax) * t
        y = ay + (by - ay) * t
        c = grid.idx(x, y)
        if c is None or grid.blocked[c[0], c[1]]:
            return False
    return True


def string_pull(grid: OccupancyGrid, path: list[tuple[float, float]]) -> list[tuple[float, float]]:
    """Greedy line-of-sight shortcut: keeps only the vertices that matter."""
    if len(path) < 3:
        return list(path)
    out = [path[0]]
    i = 0
    while i < len(path) - 1:
        j = len(path) - 1
        while j > i + 1 and not _seg_clear(grid, path[i], path[j]):
            j -= 1
        out.append(path[j])
        i = j
    return out


def chaikin(path: list[tuple[float, float]], iterations: int = 2, keep_ends: bool = True):
    """Chaikin corner cutting -> a smooth polyline the controller can track."""
    pts = list(path)
    for _ in range(iterations):
        if len(pts) < 3:
            break
        new = [pts[0]] if keep_ends else []
        for a, b in zip(pts[:-1], pts[1:]):
            q = (0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1])
            r = (0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1])
            new += [q, r]
        if keep_ends:
            new.append(pts[-1])
        pts = new
    return pts


def path_length(path: list[tuple[float, float]]) -> float:
    return sum(math.dist(a, b) for a, b in zip(path[:-1], path[1:]))


def plan(
    grid: OccupancyGrid,
    start_xy: tuple[float, float],
    goal_xy: tuple[float, float],
    method: str = "floodfill",
    smooth: str = "both",
) -> dict:
    """Full pipeline: grid -> distance field -> descend -> smooth.

    Returns a dict with the raw grid path, the smoothed path, and the field.
    """
    s = grid.nearest_free(*start_xy)
    g = grid.nearest_free(*goal_xy)
    if s is None or g is None:
        raise ValueError("start or goal has no free cell nearby")

    # Both planners must return a distance field *from the goal*, because
    # descend() walks downhill from the start cell to the zero cell.
    field = floodfill(grid, g) if method == "floodfill" else astar(grid, g, s)
    raw = descend(grid, field, s)
    if not raw:
        raise ValueError(
            "start and goal are not connected — an obstacle (inflated by the robot "
            "radius) seals the corridor. Reduce --robot-radius or widen the gaps "
            "in the layout."
        )

    smoothed = raw
    if smooth in ("string", "both"):
        smoothed = string_pull(grid, smoothed)
    if smooth in ("chaikin", "both"):
        smoothed = chaikin(smoothed, iterations=2)
    return {
        "method": method,
        "grid_path": raw,
        "path": smoothed,
        "field": field,
        "length": path_length(smoothed),
    }
