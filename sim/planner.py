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


# --------------------------------------------------------------------------
# Route planning for the U lane (start line -> goal line)
# --------------------------------------------------------------------------
# Distance the axle centre keeps from the lane edge. The ITR1502SR40A sit
# at (x=4.87, y=+/-3.27) cm (~5.86 cm from the axle centre), so keeping
# TAPE_MARGIN = 7.5 cm keeps the sensors comfortably clear of the tape in turns.
TAPE_MARGIN = 7.5

def floodfill_multi(grid: OccupancyGrid, goals: list[tuple[int, int]]) -> np.ndarray:
    """Dijkstra distance field seeded from several goal cells at once."""
    dist = np.full((grid.nx, grid.ny), np.inf, dtype=np.float64)
    pq = []
    for gi, gj in goals:
        if grid.is_free(gi, gj):
            dist[gi, gj] = 0.0
            pq.append((0.0, gi, gj))
    heapq.heapify(pq)
    blocked = grid.blocked
    nx, ny = grid.nx, grid.ny
    while pq:
        d, i, j = heapq.heappop(pq)
        if d > dist[i, j]:
            continue
        for di, dj, c in NEIGH8:
            ni, nj = i + di, j + dj
            if 0 <= ni < nx and 0 <= nj < ny and not blocked[ni, nj]:
                nd = d + c
                if nd < dist[ni, nj]:
                    dist[ni, nj] = nd
                    heapq.heappush(pq, (nd, ni, nj))
    return dist


def fillet(path: list[tuple[float, float]], cut: float = 6.0) -> list[tuple[float, float]]:
    """Round each vertex, cutting at most `cut` cm into either neighbour.

    Plain Chaikin cuts 25 % of every segment, which on a 40 cm segment pulls
    the path centimetres toward the cube it was bending around. Capping the cut
    keeps the planned clearance.
    """
    if len(path) < 3:
        return list(path)
    out = [path[0]]
    for a, b, c in zip(path[:-2], path[1:-1], path[2:]):
        la, lc = math.dist(a, b), math.dist(b, c)
        da, dc = min(cut, la / 3.0), min(cut, lc / 3.0)
        if la < 1e-9 or lc < 1e-9:
            out.append(b)
            continue
        p = (b[0] + (a[0] - b[0]) * da / la, b[1] + (a[1] - b[1]) * da / la)
        q = (b[0] + (c[0] - b[0]) * dc / lc, b[1] + (c[1] - b[1]) * dc / lc)
        m = (0.25 * p[0] + 0.5 * b[0] + 0.25 * q[0], 0.25 * p[1] + 0.5 * b[1] + 0.25 * q[1])
        out += [p, m, q]
    out.append(path[-1])
    return out


def resample(path: list[tuple[float, float]], ds: float = 1.0) -> list[tuple[float, float]]:
    """Re-space a polyline to points `ds` apart (what the tracker consumes)."""
    if len(path) < 2:
        return list(path)
    out = [path[0]]
    carry = 0.0
    for a, b in zip(path[:-1], path[1:]):
        seg = math.dist(a, b)
        if seg < 1e-9:
            continue
        t = ds - carry
        while t <= seg:
            out.append((a[0] + (b[0] - a[0]) * t / seg, a[1] + (b[1] - a[1]) * t / seg))
            t += ds
        carry = seg - (t - ds)
    if math.dist(out[-1], path[-1]) > 1e-6:
        out.append(path[-1])
    return out


def plan_route(layout, include_random: bool = True, radius: float = 7.0,
               tape_margin: float = TAPE_MARGIN, res: float = 1.0,
               start_x: float | None = None, runoff: float = 16.0,
               start_xy: tuple[float, float] | None = None) -> dict | None:
    """Plan start line -> goal line for a robot kept `radius` cm from every cube.

    The goal is the whole goal line and, when `start_x` is None, the start is
    the best point on the start line (the team chooses where to put the car).
    `start_xy` re-plans mid-run from an arbitrary position instead.
    Returns None when the inflated cubes seal the lane.
    """
    from . import arena as A

    grid = OccupancyGrid(res=res, robot_radius=radius, extra_margin=0.0,
                         tape_margin=tape_margin).build(layout, include_random=include_random)
    row = lambda x0, x1: [(i, 0) for i in range(grid.nx)
                          if x0 <= (i + 0.5) * res <= x1 and grid.is_free(i, 0)]
    field = floodfill_multi(grid, row(*A.GOAL_OPENING))
    if start_xy is not None:
        c = grid.nearest_free(*start_xy, max_ring=12)
        starts = [] if c is None else [c]
    else:
        starts = row(*A.START_OPENING)
        if start_x is not None:
            starts = sorted(starts, key=lambda c: abs((c[0] + 0.5) * res - start_x))[:1]
    starts = [c for c in starts if np.isfinite(field[c])]
    if not starts:
        return None
    s = min(starts, key=lambda c: field[c])
    raw = descend(grid, field, s)
    if not raw:
        return None
    pts = fillet(string_pull(grid, raw))
    sx, ex = pts[0][0], pts[-1][0]
    head = [start_xy] if start_xy is not None else [(sx, A.START_Y)]
    full = resample(head + pts + [(ex, -runoff)], 1.0)
    return {"path": full, "grid": grid, "radius": radius, "start_x": sx,
            "length": path_length(full), "field": field}


def plan_max_clearance(layout, include_random: bool = True,
                       radii: tuple[float, ...] = (10.0, 9.5, 9.0, 8.5, 8.0, 7.5, 7.0, 6.5, 6.0, 5.5),
                       detour: float = 1.10, **kw) -> tuple[dict | None, list[tuple[float, float | None]]]:
    """Widest-margin route that is not much longer than the shortest one.

    A clean run is worth more than a fast one (-5 per fault = 30 s of speed
    bonus), so take the largest cube margin whose route is within `detour`
    of the shortest feasible route. Returns (route, [(radius, length|None)]).
    """
    routes = [(r, plan_route(layout, include_random, radius=r, **kw)) for r in radii]
    table = [(r, None if rt is None else rt["length"]) for r, rt in routes]
    ok = [(r, rt) for r, rt in routes if rt is not None]
    if not ok:
        return None, table
    shortest = min(rt["length"] for _, rt in ok)
    for r, rt in ok:                       # radii are in descending order
        if rt["length"] <= detour * shortest:
            return rt, table
    return ok[-1][1], table
