"""Matplotlib rendering for the arena, the occupancy grid and the planned path."""

from __future__ import annotations

import math

import matplotlib

matplotlib.use("Agg")  # headless-safe; main.py saves PNGs
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import Rectangle, Polygon

from . import arena as A
from .grid import OccupancyGrid

TAPE = "#111111"
FORBIDDEN_FILL = "#e8a0a0"
STATIC_FILL = "#c9c9c9"
RANDOM_FILL = "#f0b040"
PATH_COLOR = "#1f5fd0"
TRAIL_COLOR = "#d02020"


def new_fig(layout, title: str = "", figsize=(11, 7.4)):
    fig, ax = plt.subplots(figsize=figsize)
    draw_arena(ax, layout)
    ax.set_xlim(-12, A.ARENA_W + 12)
    ax.set_ylim(-16, A.ARENA_H + 12)
    ax.set_aspect("equal")
    ax.set_title(title)
    ax.set_xlabel("X (cm)")
    ax.set_ylabel("Y (cm)")
    ax.grid(True, linestyle=":", alpha=0.35)
    return fig, ax


def draw_arena(ax, layout, show_grid60: bool = True) -> None:
    # 60 cm floor tiles (the lecture-hall tiles)
    if show_grid60:
        for x in (60, 120):
            ax.plot([x, x], [0, A.ARENA_H], color="#999999", lw=0.8, ls="--", alpha=0.5)
        ax.plot([0, A.ARENA_W], [60, 60], color="#999999", lw=0.8, ls="--", alpha=0.5)

    # forbidden centre block
    fx0, fy0, fx1, fy1 = A.FORBIDDEN
    ax.add_patch(
        Rectangle(
            (fx0, fy0), fx1 - fx0, fy1 - fy0,
            facecolor=FORBIDDEN_FILL, edgecolor=TAPE, lw=1.5, hatch="///", alpha=0.65,
            zorder=1,
        )
    )
    ax.text(
        (fx0 + fx1) / 2, (fy0 + fy1) / 2, "CẤM ĐI TẮT\n= ra khỏi map",
        ha="center", va="center", fontsize=10, color="#8a1a1a", zorder=2,
    )

    # tape walls (U outline + centre block)
    for p0, p1 in A.tape_walls():
        ax.plot([p0[0], p1[0]], [p0[1], p1[1]], color=TAPE, lw=4.0,
                solid_capstyle="butt", zorder=3)

    # start / goal lines
    ax.plot(list(A.START_OPENING), [0, 0], color="#12a150", lw=4.0, ls=(0, (6, 4)), zorder=4)
    ax.plot(list(A.GOAL_OPENING), [0, 0], color="#111111", lw=4.0, ls=(0, (2, 2)), zorder=4)
    ax.text(30, -7, "XUẤT PHÁT", ha="center", va="top", fontsize=9, color="#12a150")
    ax.text(150, -7, "ĐÍCH", ha="center", va="top", fontsize=9, color="#111111")

    # obstacles
    for ob in layout.obstacles(include_random=False):
        x0, y0, x1, y1 = ob.rect
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, facecolor=STATIC_FILL,
                               edgecolor="#333333", lw=1.0, zorder=5))
    for ob in layout.random_obstacles:
        x0, y0, x1, y1 = ob.rect
        ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, facecolor=RANDOM_FILL,
                               edgecolor="#333333", lw=1.0, hatch="//", zorder=6))

    # start / goal markers
    ax.plot(*A.START[:2], "o", color="#12a150", ms=10, zorder=7)
    ax.plot(*A.GOAL[:2], "x", color="#111111", ms=12, mew=3, zorder=7)


def draw_grid(ax, grid: OccupancyGrid, alpha: float = 0.18) -> None:
    img = grid.as_image()  # (ny, nx), 1 = free
    ax.imshow(img, origin="lower", cmap="Greys", alpha=alpha,
              extent=(0, A.ARENA_W, 0, A.ARENA_H), zorder=0, vmin=0, vmax=1.6)


def draw_path(ax, path, color=PATH_COLOR, label="Golden Path", lw=2.6, marker=".-") -> None:
    if not path:
        return
    xs = [p[0] for p in path]
    ys = [p[1] for p in path]
    ax.plot(xs, ys, marker, color=color, lw=lw, ms=5, label=label, zorder=8)


def draw_trail(ax, trail, color=TRAIL_COLOR, label="Robot chạy", lw=2.0) -> None:
    if not trail:
        return
    ax.plot([p[0] for p in trail], [p[1] for p in trail], "-", color=color,
            lw=lw, alpha=0.9, label=label, zorder=9)


def draw_robot(ax, pose, color="#0a3d91") -> None:
    from .arena import ROBOT_LENGTH, ROBOT_WIDTH

    hl, hw = ROBOT_LENGTH / 2.0, ROBOT_WIDTH / 2.0
    c, s = math.cos(pose.th), math.sin(pose.th)
    pts = [(-hl, -hw), (hl, -hw), (hl, hw), (-hl, hw)]
    poly = [(pose.x + px * c - py * s, pose.y + px * s + py * c) for px, py in pts]
    ax.add_patch(Polygon(poly, closed=True, facecolor=color, edgecolor="black",
                         alpha=0.85, zorder=10))


def draw_tof(ax, pose, readings, max_range=80.0, color="#e06a00") -> None:
    from .sensors import TOF_ANGLES

    for (ang, label), r in zip(TOF_ANGLES, [readings[l] for _, l in TOF_ANGLES]):
        a = pose.th + math.radians(ang)
        rr = min(r, max_range)
        ax.plot([pose.x, pose.x + rr * math.cos(a)],
                [pose.y, pose.y + rr * math.sin(a)],
                "-", color=color, lw=1.0, alpha=0.7, zorder=9)
