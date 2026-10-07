"""Entry point: plan and simulate both competition runs, then save figures.

    python -m sim.main --layout sim/layouts/demo.json --out sim/out

Run 1 (map scan): plan with the 8 static obstacles only -> "golden path".
Run 2 (scored):   the two random cubes are dropped in the goal column; the robot
                  starts on the golden path, spots a cube with the ToF fan,
                  re-floods the grid and re-routes around it.
"""

from __future__ import annotations

import argparse
import math
import random
from pathlib import Path

import matplotlib.pyplot as plt

from . import arena as A
from . import plot as P
from .grid import OccupancyGrid
from .planner import floodfill, descend, string_pull, chaikin, path_length, plan
from .robot import Pose, follow
from .sensors import tof_readings, line_sensors, TOF_ANGLES


# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------
def heading_pose(xy, deg):
    return Pose(xy[0], xy[1], math.radians(deg))


def goal_xy():
    # plan to a point just inside the goal opening; the final dash through the
    # goal line is a straight segment handled by the controller.
    return (150.0, 3.0)


def replan_from(grid, pose_xy, smooth="both"):
    g = grid.nearest_free(*goal_xy())
    s = grid.nearest_free(*pose_xy)
    if g is None or s is None:
        return []
    field = floodfill(grid, g)
    raw = descend(grid, field, s)
    if not raw:
        return []
    if smooth in ("string", "both"):
        raw = string_pull(grid, raw)
    if smooth in ("chaikin", "both"):
        raw = chaikin(raw, iterations=2)
    return raw


def detect_new(pose, known_centers, truth, max_range=60.0, half_fan=60.0):
    """Return random obstacles the ToF fan can see right now and that are not
    yet in the robot's belief map."""
    found = []
    for ob in truth:
        c = (ob.x, ob.y)
        if any(math.dist(c, k) < 6.0 for k in known_centers):
            continue
        d = math.dist((pose.x, pose.y), c)
        if d > max_range:
            continue
        brg = math.degrees(math.atan2(ob.y - pose.y, ob.x - pose.x) - pose.th)
        brg = (brg + 180) % 360 - 180
        if abs(brg) <= half_fan:
            found.append(ob)
    return found


# --------------------------------------------------------------------------
# scenarios
# --------------------------------------------------------------------------
def run1(layout, res, radius, out_dir: Path, method="floodfill"):
    grid = OccupancyGrid(res=res, robot_radius=radius).build(layout, include_random=False)
    result = plan(grid, A.START[:2], goal_xy(), method=method)
    print(f"[run1] free={grid.free_ratio():.2%}  waypoints={len(result['path'])}  "
          f"length={result['length']:.1f} cm")

    # drive the golden path
    robot, t, ok = follow(result["path"], heading_pose(A.START[:2], A.START[2]),
                          v_max=45.0, lookahead=12.0)
    print(f"[run1] simulated drive: {t:.1f} s, reached={ok}")

    fig, ax = P.new_fig(layout, "LƯỢT 1 — Quét map: 8 vật cản tĩnh → Golden Path")
    P.draw_grid(ax, grid)
    P.draw_path(ax, result["path"], label="Golden Path (A*)")
    P.draw_trail(ax, robot.trail, label="Xe chạy mô phỏng")
    P.draw_robot(ax, heading_pose(A.START[:2], A.START[2]))
    ax.legend(loc="upper right", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_dir / "run1_golden_path.png", dpi=130)
    plt.close(fig)

    return grid, result


def run2(layout_full, grid_run1, res, radius, out_dir: Path, method="floodfill"):
    """Offline comparison: plan with the random cubes already known."""
    grid = OccupancyGrid(res=res, robot_radius=radius).build(layout_full, include_random=True)
    result = plan(grid, A.START[:2], goal_xy(), method=method)
    print(f"[run2] offline re-plan: waypoints={len(result['path'])}  "
          f"length={result['length']:.1f} cm")

    fig, ax = P.new_fig(layout_full, "LƯỢT 2 — Có 2 vật cản ngẫu nhiên (đã biết trước)")
    P.draw_grid(ax, grid)
    P.draw_path(ax, result["path"], label="Golden Path mới")
    ax.legend(loc="upper right", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_dir / "run2_offline_replan.png", dpi=130)
    plt.close(fig)
    return result


def run2_online(layout_full, res, radius, out_dir: Path, rng, method="floodfill"):
    """Online: start on the golden path, detect the cubes with ToF, re-flood."""
    truth = layout_full.random_obstacles
    belief = OccupancyGrid(res=res, robot_radius=radius).build(layout_full, include_random=False)
    path = replan_from(belief, A.START[:2])
    pose = heading_pose(A.START[:2], A.START[2])

    known_centers = []
    detections: list[tuple[float, float, float]] = []  # x, y, time
    trail = [(pose.x, pose.y)]
    dt = 0.02
    i = 0
    t = 0.0
    reached = False
    events = []

    from .robot import Robot
    robot = Robot(pose=pose, v_max=40.0, lookahead=12.0)
    robot.trail = trail

    while t < 120.0:
        # --- perceive ---
        new = detect_new(pose, known_centers, truth)
        if new:
            for ob in new:
                belief.add_obstacle(ob)
                known_centers.append((ob.x, ob.y))
                detections.append((ob.x, ob.y, t))
                events.append(f"  t={t:5.1f}s phát hiện vật cản ngẫu nhiên tại ({ob.x:.0f},{ob.y:.0f})")
            path = replan_from(belief, (pose.x, pose.y))
            events.append(f"  t={t:5.1f}s floodfill lại → {len(path)} waypoints")
            i = 0

        if not path:
            events.append(f"  t={t:5.1f}s KHÔNG còn đường đi")
            break

        i, _, done = robot.step(path, i, dt)
        pose = robot.pose
        trail.append((pose.x, pose.y))
        t += dt
        if done:
            reached = True
            break

    print(f"[run2-online] {t:.1f} s, reached={reached}, "
          f"{len(detections)} vật cản phát hiện")
    for e in events:
        print(e)

    fig, ax = P.new_fig(layout_full, "LƯỢT 2 — Online: ToF phát hiện → floodfill lại → né")
    P.draw_grid(ax, belief)
    P.draw_trail(ax, trail, label="Quỹ đạo online")
    for (dx, dy, tt) in detections:
        ax.plot(dx, dy, "*", color="#d02020", ms=16, zorder=11)
        ax.annotate(f"phát hiện {tt:.0f}s", (dx, dy), textcoords="offset points",
                    xytext=(6, 8), fontsize=8, color="#d02020")
    ax.legend(loc="upper right", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_dir / "run2_online.png", dpi=130)
    plt.close(fig)
    return {"time": t, "reached": reached, "detections": len(detections)}


# --------------------------------------------------------------------------
def main(argv=None):
    ap = argparse.ArgumentParser(description="UET Micromouse arena simulator")
    ap.add_argument("--layout", default=str(Path(__file__).parent / "layouts" / "demo.json"))
    ap.add_argument("--out", default=str(Path(__file__).parent / "out"))
    ap.add_argument("--res", type=float, default=2.0)
    ap.add_argument("--robot-radius", type=float, default=6.0)
    ap.add_argument("--method", default="floodfill", choices=["floodfill", "astar"])
    ap.add_argument("--seed", type=int, default=7)
    args = ap.parse_args(argv)

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    base = A.Layout.load(args.layout)
    rng = random.Random(args.seed)
    layout_full = base.with_random(rng)
    print(f"layout={base.name}  random A→{[(o.x,o.y) for o in layout_full.random_obstacles[:1]]} "
          f"B→{[(o.x,o.y) for o in layout_full.random_obstacles[1:]]}")

    grid, r1 = run1(base, args.res, args.robot_radius, out_dir, args.method)
    run2(layout_full, grid, args.res, args.robot_radius, out_dir, args.method)
    stats = run2_online(layout_full, args.res, args.robot_radius, out_dir, rng, args.method)

    print(f"\nXong. Hình ở {out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
