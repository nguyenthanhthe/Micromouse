"""Scripted baseline for the RL environment.

It proves the reward in `sim/env.py` is achievable and calibrates the scale:
a classical planner + pure-pursuit follower should score clearly positive on
every stage, which is the bar a learned policy must beat.

    python -m sim.rl_baseline
"""

from __future__ import annotations

import math
from pathlib import Path

import numpy as np

from . import arena as A
from . import params as P
from .arena import Layout
from .env import CURRICULUM, MicromouseEnv, _Pose
from .grid import OccupancyGrid
from .planner import plan


class PathFollower:
    """Stateful pure-pursuit follower over a fixed waypoint list.

    The index must persist across control steps; recomputing it from zero each
    step makes the robot aim back at the first waypoint once it has moved on.
    """

    def __init__(self, path: list[tuple[float, float]], lookahead: float = P.LOOKAHEAD):
        self.path = path
        self.look = lookahead
        self.i = 0

    def action(self, env: MicromouseEnv) -> tuple[float, float]:
        if not self.path:
            return (0.0, 0.0)
        n = len(self.path)
        # advance while the current waypoint is inside the lookahead circle
        while self.i < n - 1 and math.dist((env.x, env.y), self.path[self.i]) < self.look:
            self.i += 1
        tx, ty = self.path[min(self.i, n - 1)]
        dx, dy = tx - env.x, ty - env.y
        alpha = math.atan2(dy, dx) - env.th
        alpha = math.atan2(math.sin(alpha), math.cos(alpha))
        ld = max(1e-3, math.hypot(dx, dy))
        v_des = env.p.v_max * max(0.2, 1.0 - abs(alpha) / math.pi)
        w_des = 2.0 * v_des * math.sin(alpha) / ld
        return (
            float(np.clip(v_des / env.p.v_max, -1, 1)),
            float(np.clip(w_des / env.p.w_max, -1, 1)),
        )


def run_stage(stage: int, episodes: int = 5, seed: int = 0) -> dict:
    here = Path(__file__).resolve().parent
    layout = Layout.load(here / "layouts" / "demo.json")
    rets, times, passed = [], [], []

    for ep in range(episodes):
        env = MicromouseEnv(layout=layout, stage=stage, seed=seed + ep)
        env.reset(seed=seed + ep)

        # plan once on the known (static-only) map, like run 1 -> golden path
        grid = OccupancyGrid(res=2.0, robot_radius=6.0, extra_margin=1.0)
        grid.build(env.layout, include_random=False)
        try:
            path = plan(grid, (env.x, env.y), (150.0, 3.0))["path"]
        except ValueError:
            path = []

        total = 0.0
        follower = PathFollower(path)
        for _ in range(env.max_steps):
            a = follower.action(env)
            _, r, term, trunc, info = env.step(a)
            total += r
            if term or trunc:
                break
        rets.append(total)
        times.append(info["time"])
        passed.append(info["passed"])

    return {
        "stage": CURRICULUM[stage].name,
        "return_mean": float(np.mean(rets)),
        "time_mean": float(np.mean(times)),
        "passed_mean": float(np.mean(passed)),
    }


if __name__ == "__main__":
    print("scripted baseline (classical planner + pure pursuit)")
    for si in range(len(CURRICULUM)):
        r = run_stage(si, episodes=5)
        print(
            f"  stage {si} ({r['stage']:6s})  return={r['return_mean']:8.2f}  "
            f"time={r['time_mean']:6.2f}s  passed={r['passed_mean']:.1f}"
        )
