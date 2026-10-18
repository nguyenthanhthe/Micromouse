"""Run-2 map solver: drive the planned route, find the random cube, score it.

The static map is published with the rules, so the route through the 17 fixed
cubes is known before the car is switched on. Run 2 adds one cube on one of 4
marked spots. Two ways to deal with it:

    "vote"    drive the best static route; the ToF fan votes on which spot is
              occupied (hits) or empty (misses); re-plan when one is confirmed.
              Creeps, then holds, in front of a spot it has not resolved.
    "robust"  plan once with a cube on ALL four spots. No detection needed -
              if such a route exists it cannot be surprised.
"""

from __future__ import annotations

import math
import random
from dataclasses import dataclass

from . import arena as A
from . import params as P
from .planner import plan_max_clearance, plan_route
from .robot import Errors, Pose, Robot
from .rules import Scorer
from .sensors import CONE_CORE, CONE_WIDE, line_sensors, tof_readings

# ToF voting (simulator only: the firmware halts for the random cube, it does not re-plan yet)
VOTE_HIT_TOL = 8.0         # cm
VOTE_MIN_HITS = 6
VOTE_MIN_MISSES = 6
VOTE_VISIBLE_GAIN = 8.0    # cm a candidate must stand in front of the static scene
VOTE_RATIO = 3             # hits must outnumber misses (and vice versa) this many times
CAUTION_LOOK = 40          # path points (cm) scanned for an unresolved spot
HOLD_LOOK = 12
CAUTION_SPEED = 12.0       # cm/s
HOLD_TIMEOUT = 2.5         # s, then assume the spot is occupied
SPOT_MARGIN = P.BODY_HALF_WIDTH + 2.0

# Line guard
GUARD_OFF_Y = 20.0         # legs: ignore line guard near the start / goal line
GUARD_TIME = 0.25          # s of corrective steering per trigger
GUARD_OMEGA = 1.5          # rad/s
GUARD_SPEED = 12.0


@dataclass
class RunConfig:
    v_cruise: float = P.V_CRUISE
    dt: float = 0.01
    strategy: str = "vote"         # "vote" | "robust"
    line_guard: bool = True
    time_limit: float = P.RUN2_TIME_LIMIT
    tof_range: float = P.TOF_RANGE_EFFECTIVE
    stall_time: float = 12.0       # no progress this long -> give up


def golden_route(layout: A.Layout, strategy: str = "vote", **kw):
    """Route planned before the run. Returns (route | None, radius table)."""
    if strategy == "robust":
        return plan_max_clearance(layout.with_all_candidates(), include_random=True, **kw)
    return plan_max_clearance(layout, include_random=False, **kw)


def _path_hits(path, i0: int, n: int, rect) -> bool:
    x0, y0, x1, y1 = rect
    for x, y in path[i0:i0 + n]:
        if x0 <= x <= x1 and y0 <= y <= y1:
            return True
    return False


def simulate(truth: A.Layout, route: dict, cfg: RunConfig = RunConfig(),
             err: Errors = Errors(), rng: random.Random | None = None,
             p: P.HardwareParams = P.DEFAULT) -> dict:
    """One scored run. `truth` holds the cube actually on the floor."""
    rng = rng or random.Random(0)
    path = route["path"]
    radius = route["radius"]
    robot = Robot.at_start(path[0][0], path[0][1], math.radians(A.START[2]), p, err, cfg.v_cruise)
    scorer = Scorer(truth, p)
    cubes_true = truth.obstacles(include_random=True)
    statics = truth.obstacles(include_random=False)

    voting = cfg.strategy == "vote" and bool(truth.random_candidates)
    cands = [truth.candidate(k) for k in range(len(truth.random_candidates))] if voting else []
    unresolved = set(range(len(cands)))
    hits = [0] * len(cands)
    misses = [0] * len(cands)
    assumed: set[int] = set()      # spots treated as occupied without proof
    found: int | None = None
    events: list[str] = []

    def replan(reason: str) -> bool:
        nonlocal path
        belief = truth.with_random(None)
        belief.random_obstacles = [cands[k] for k in sorted(assumed | ({found} if found is not None else set()))]
        for r in [radius] + [x for x in (7.0, 6.5, 6.0, 5.5) if x < radius]:
            rt = plan_route(belief, include_random=True, radius=r, start_xy=(robot.est.x, robot.est.y))
            if rt is not None:
                path, robot.i = rt["path"], 0
                events.append(f"t={t:5.1f}s {reason} -> floodfill lại (r={r:.1f} cm, {rt['length']:.0f} cm)")
                return True
        events.append(f"t={t:5.1f}s {reason} -> KHÔNG còn đường")
        return False

    t = 0.0
    next_tof = 0.0
    guard_until, guard_w = 0.0, 0.0
    guard_hits = 0
    hold_since: float | None = None
    best_prog, best_prog_t = -math.inf, 0.0
    blocked = False

    while t < cfg.time_limit and not scorer.finished and not scorer.off_map and not blocked:
        # -- ToF voting on the unresolved spots (30 Hz) ----------------------
        if unresolved and t >= next_tof:
            next_tof = t + 1.0 / P.TOF_RATE_HZ
            meas = tof_readings(robot.true, cubes_true, cfg.tof_range, rng)
            # The belief pose is a few cm / degrees off, so a static cube can
            # clip the real cone while missing the predicted one. Compare with
            # what the statics could return anywhere near the cone (wide), and
            # only expect a candidate that fills the middle of it (core).
            base = tof_readings(robot.est, statics, cfg.tof_range, rays=CONE_WIDE)
            for k in sorted(unresolved):
                exp = tof_readings(robot.est, [cands[k]], cfg.tof_range, rays=CONE_CORE)
                for lab, e in exp.items():
                    if e > base[lab] - VOTE_VISIBLE_GAIN:
                        continue           # this sensor cannot tell: spot hidden or out of range
                    if abs(meas[lab] - e) < VOTE_HIT_TOL:
                        hits[k] += 1
                    elif meas[lab] > e + VOTE_HIT_TOL:
                        misses[k] += 1
            for k in sorted(unresolved):
                if hits[k] >= VOTE_MIN_HITS and hits[k] >= VOTE_RATIO * misses[k]:
                    found, unresolved = k, set()
                    x, y = truth.random_candidates[k]
                    msg = f"ToF xác nhận vật ngẫu nhiên ở vị trí {k + 1} ({x:.0f},{y:.0f})"
                    if assumed or _path_hits(path, robot.i, len(path), A.inflate_rect(cands[k].rect, radius)):
                        assumed.clear()
                        blocked = not replan(msg)
                    else:
                        events.append(f"t={t:5.1f}s {msg}, không nằm trên đường -> giữ nguyên")
                    break
                if misses[k] >= VOTE_MIN_MISSES and misses[k] >= VOTE_RATIO * hits[k]:
                    unresolved.discard(k)
                    events.append(f"t={t:5.1f}s ToF loại vị trí {k + 1}")
                    if k in assumed:
                        assumed.discard(k)
                        blocked = not replan(f"vị trí {k + 1} hoá ra trống")

        # -- caution / hold in front of a spot we know nothing about ---------
        v_cap = None
        if unresolved:
            hold = False
            for k in unresolved - assumed:
                rect = A.inflate_rect(cands[k].rect, SPOT_MARGIN)
                if _path_hits(path, robot.i, CAUTION_LOOK, rect):
                    v_cap = CAUTION_SPEED
                    hold = hold or _path_hits(path, robot.i, HOLD_LOOK, rect)
            if hold:
                v_cap = 0.0
                hold_since = t if hold_since is None else hold_since
                if t - hold_since > HOLD_TIMEOUT:
                    k = min(unresolved - assumed,
                            key=lambda q: math.dist((robot.est.x, robot.est.y), truth.random_candidates[q]))
                    assumed.add(k)
                    hold_since = None
                    blocked = not replan(f"chưa phân biệt được vị trí {k + 1}, coi như có vật")
            else:
                hold_since = None

        # -- ITR1502 line guard ---------------------------------------------
        w_bias = 0.0
        if cfg.line_guard:
            in_leg = robot.est.x < 60.0 or robot.est.x > 120.0
            if not (in_leg and robot.est.y < GUARD_OFF_Y):
                left, right = line_sensors(robot.true)
                if (left or right) and t >= guard_until:
                    guard_hits += 1
                    guard_until = t + GUARD_TIME
                    guard_w = (-GUARD_OMEGA if left else 0.0) + (GUARD_OMEGA if right else 0.0)
            if t < guard_until:
                w_bias = guard_w
                v_cap = GUARD_SPEED if v_cap is None else min(v_cap, GUARD_SPEED)

        robot.step(path, cfg.dt, v_cap, w_bias)
        t += cfg.dt
        scorer.update(robot.true, t)

        if scorer.progress > best_prog + 0.05:
            best_prog, best_prog_t = scorer.progress, t
        elif t - best_prog_t > cfg.stall_time:
            events.append(f"t={t:5.1f}s kẹt (không tiến thêm {cfg.stall_time:.0f}s)")
            break

    res = scorer.result()
    res["events"] = sorted(events + res["events"])
    res.update(elapsed=t, trail=robot.trail, path=path, guard_hits=guard_hits,
               found=found, assumed=sorted(assumed), saturated=robot.saturated,
               est_error=math.dist((robot.true.x, robot.true.y), (robot.est.x, robot.est.y)),
               final_pose=Pose(robot.true.x, robot.true.y, robot.true.th))
    return res


def monte_carlo(layout: A.Layout, route: dict, cfg: RunConfig, n: int, seed: int = 1,
                err_scale: float = 1.0) -> dict:
    """n runs with random dead-reckoning errors and a random cube draw."""
    rng = random.Random(seed)
    n_c = len(layout.random_candidates)
    rows = []
    for _ in range(n):
        k = rng.randrange(n_c) if n_c else None
        r = simulate(layout.with_random(k), route, cfg, Errors.sample(rng, err_scale), rng)
        rows.append(r)
    fin = [r for r in rows if r["finished"]]
    mean = lambda xs: sum(xs) / len(xs) if xs else float("nan")
    return {
        "n": n,
        "finish_rate": len(fin) / n,
        "clean_rate": sum(1 for r in rows if r["clean"] > 0) / n,
        "score_mean": mean([r["score"] for r in rows]),
        "score_min": min(r["score"] for r in rows),
        "time_mean": mean([r["time"] for r in fin]),
        "displaced_per_run": mean([r["displaced"] for r in rows]),
        "wheel_faults_per_run": mean([r["wheel_faults"] for r in rows]),
        "guard_hits_per_run": mean([r["guard_hits"] for r in rows]),
        "est_error_mean": mean([r["est_error"] for r in rows]),
    }
