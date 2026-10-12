"""Matplotlib rendering of the arena, the planned route and a simulated run."""

from __future__ import annotations

import math

import matplotlib

matplotlib.use("Agg")  # headless-safe; main.py saves PNGs
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon, Rectangle

from . import arena as A
from . import params as P
from .robot import Pose, body_corners
from .sensors import sensor_pose

TAPE = "#111111"
FLOOR = "#e9ebe6"
FORBIDDEN_FILL = "#e8a0a0"
STATIC_FILL = "#c4c9c6"
RANDOM_FILL = "#f0b040"
PART_LINE = "#8a5cf0"
PATH_COLOR = "#1f5fd0"
TRAIL_COLOR = "#d02020"


def new_fig(layout, title: str = "", figsize=(11.5, 8.2)):
    fig, ax = plt.subplots(figsize=figsize)
    draw_arena(ax, layout)
    ax.set_xlim(-10, A.ARENA_W + 10)
    ax.set_ylim(-22, A.ARENA_H + 8)
    ax.set_aspect("equal")
    ax.set_title(title, fontsize=11)
    ax.set_xlabel("X (cm)")
    ax.set_ylabel("Y (cm)")
    return fig, ax


def draw_arena(ax, layout, show_parts: bool = True) -> None:
    w, h, tw = A.ARENA_W, A.ARENA_H, A.TAPE_WIDTH
    fx0, fy0, fx1, fy1 = A.FORBIDDEN

    # lane floor (the U)
    for x0, y0, x1, y1 in ((0, 0, 60, h), (0, 60, w, h), (120, 0, w, h)):
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, facecolor=FLOOR, edgecolor="none", zorder=0))
    ax.add_patch(Rectangle((fx0, fy0), fx1 - fx0, fy1 - fy0, facecolor=FORBIDDEN_FILL,
                           edgecolor="none", hatch="///", alpha=0.55, zorder=1))
    ax.text(90, 30, "CẤM ĐI TẮT\n= ra khỏi map", ha="center", va="center", fontsize=10,
            color="#8a1a1a", zorder=2)

    # black tape, laid outside the lane edge
    for x0, y0, x1, y1 in ((-tw, 0, 0, h + tw), (-tw, h, w + tw, h + tw), (w, 0, w + tw, h + tw),
                           (fx0, 0, fx0 + tw, fy1), (fx0, fy1 - tw, fx1, fy1), (fx1 - tw, 0, fx1, fy1)):
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, facecolor=TAPE, edgecolor="none", zorder=3))

    if show_parts:
        for (x0, y0), (x1, y1) in A.part_lines():
            ax.plot([x0, x1], [y0, y1], color=PART_LINE, lw=0.8, ls=(0, (4, 3)), alpha=0.75, zorder=2)

    ax.plot(list(A.START_OPENING), [0, 0], color="#12a150", lw=3.5, ls=(0, (5, 3)), zorder=4)
    ax.plot(list(A.GOAL_OPENING), [0, 0], color="#111111", lw=3.5, ls=(0, (1.5, 1.5)), zorder=4)
    ax.text(30, -18, "XUẤT PHÁT", ha="center", fontsize=9, color="#12a150", weight="bold")
    ax.text(150, -18, "ĐÍCH", ha="center", fontsize=9, color="#111111", weight="bold")

    for ob in layout.obstacles(include_random=False):
        x0, y0, x1, y1 = ob.rect
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, facecolor=STATIC_FILL,
                               edgecolor="#4a5057", lw=1.4, zorder=5))
    placed = {(ob.x, ob.y) for ob in layout.random_obstacles}
    for k, (cx, cy) in enumerate(layout.random_candidates):
        x0, y0, x1, y1 = A.rect_from_center(cx, cy, A.OBSTACLE_SIZE)
        on = (cx, cy) in placed
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0,
                               facecolor=RANDOM_FILL if on else "none",
                               edgecolor="#b07a10", lw=1.4, ls="-" if on else "--", zorder=6))
        ax.text(cx, cy, f"?{k + 1}", ha="center", va="center", fontsize=8, color="#6b4a00", zorder=7)


def draw_grid(ax, grid, alpha: float = 0.22) -> None:
    """Shade the cells the axle centre may not enter (inflated cubes + tape margin)."""
    img = grid.blocked.T.astype(float)
    ax.imshow(img, origin="lower", cmap="Reds", alpha=alpha * img, vmin=0, vmax=1.6,
              extent=(0, A.ARENA_W, 0, A.ARENA_H), zorder=1, interpolation="nearest")


def draw_path(ax, path, color=PATH_COLOR, label="Golden path", lw=2.2, ls="-") -> None:
    if path:
        ax.plot([q[0] for q in path], [q[1] for q in path], ls, color=color, lw=lw, label=label, zorder=8)


def draw_trail(ax, trail, color=TRAIL_COLOR, label="Xe chạy mô phỏng", lw=1.6) -> None:
    if trail:
        ax.plot([q[0] for q in trail], [q[1] for q in trail], "-", color=color, lw=lw,
                alpha=0.9, label=label, zorder=9)


def draw_robot(ax, pose: Pose, color="#0a3d91", alpha=0.85, tof: bool = False) -> None:
    ax.add_patch(Polygon(body_corners(pose), closed=True, facecolor=color, edgecolor="black",
                         lw=0.6, alpha=alpha, zorder=10))
    if tof:
        for mount in P.TOF_MOUNTS:
            sx, sy, sa = sensor_pose(pose, mount)
            r = 30.0
            for off in (-P.TOF_HALF_FOV_DEG, P.TOF_HALF_FOV_DEG):
                a = sa + math.radians(off)
                ax.plot([sx, sx + r * math.cos(a)], [sy, sy + r * math.sin(a)],
                        "-", color="#e06a00", lw=0.7, alpha=0.8, zorder=9)


def draw_footprints(ax, trail, every_cm: float = 14.0, color="#0a3d91") -> None:
    """Ghost the chassis outline along a trail so body-to-cube gaps are visible."""
    if len(trail) < 3:
        return
    acc = 0.0
    for a, b in zip(trail[:-1], trail[1:]):
        acc += math.dist(a, b)
        if acc >= every_cm:
            acc = 0.0
            th = math.atan2(b[1] - a[1], b[0] - a[0])
            ax.add_patch(Polygon(body_corners(Pose(b[0], b[1], th)), closed=True, facecolor="none",
                                 edgecolor=color, lw=0.5, alpha=0.55, zorder=8))
