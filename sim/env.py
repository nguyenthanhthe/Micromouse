"""Gymnasium environment for the UET Micromouse task.

The reward function is a direct transcription of the official scoring sheet
(`docs/Luat thi Nhung chinh thuc.pdf`, 04/10/2026) plus a small, potential-based
shaping term so a learner gets a gradient before it ever reaches the goal.

Scoring (rules, run 2 only):
    +10  pass a static obstacle   (both wheels cross the "pass line" through the
                                   obstacle's far edge, obstacle still upright,
                                   robot stayed inside the map)
    +15  pass a random obstacle
    +40  reach the goal (whole body crosses the goal line)
    +(240 - t)/6   speed bonus, t in seconds
    +10  clean run (no violations)
    -5   a wheel fully outside the black tape
    -5   knock an obstacle out of place (and that obstacle scores nothing)
    -10  need to be reset by hand
    out of the map / driving into the "CAM DI TAT" block -> run not recognised
    (modeled here as a large terminal penalty)

Three curriculum stages (the user's plan):
    stage 0  "empty"   no obstacles at all           - learn the kinematics + U
    stage 1  "sparse"  a few obstacles (static+rand)  - learn avoidance
    stage 2  "full"    8 static + 2 random            - the real competition

Design notes
------------
* Action is continuous (v, w) normalised to [-1, 1]; the same two numbers the
  firmware's motor loop consumes, so a policy can be distilled for the STM32.
* Observation is 18 numbers built only from quantities the real robot has
  (encoder/IMU pose, 4 ToF ranges, 5 line sensors, goal vector). No privileged
  information, so sim-to-real stays honest.
* Shaping is potential-based (Ng et al. 1999): r_shape = gamma*Phi(s') - Phi(s)
  with Phi = -normalised distance to goal. This cannot change the optimal
  policy, only speed up learning.
"""

from __future__ import annotations

import math
from dataclasses import dataclass

import numpy as np

try:
    import gymnasium as gym
    from gymnasium import spaces

    _HAS_GYM = True
except Exception:  # pragma: no cover - gymnasium is installed in this repo
    _HAS_GYM = False

from . import arena as A
from . import params as P
from .arena import Layout
from .sensors import tof_readings, outside_map, TOF_MAX_RANGE


# --------------------------------------------------------------------------
# Reward weights (rules + shaping)
# --------------------------------------------------------------------------
@dataclass(frozen=True)
class RewardWeights:
    # --- exactly the rule sheet ---
    goal: float = 40.0
    static_pass: float = 10.0
    random_pass: float = 15.0
    speed_t_max: float = 240.0        # (240 - t)/6, t in s
    speed_div: float = 6.0
    clean: float = 10.0
    tape_penalty: float = -5.0        # per wheel fully off the tape
    displace_penalty: float = -5.0    # per obstacle knocked out of place
    adjust_penalty: float = -10.0     # per manual reset
    out_of_map: float = -50.0         # terminal; rules = "not recognised"

    # --- shaping / regularisation (small, not in the rules) ---
    shape_scale: float = 5.0          # multiplies the potential-based term
    step_penalty: float = -0.02       # per control step (nudges speed)
    action_penalty: float = -0.01     # per step, penalises jerk
    collision_penalty: float = -1.0   # touching a cube without displacing it
    forbidden_penalty: float = -20.0  # entering the centre block (terminal)


# --------------------------------------------------------------------------
# Curriculum
# --------------------------------------------------------------------------
@dataclass(frozen=True)
class Stage:
    name: str
    n_static: int
    n_random: int
    note: str = ""


CURRICULUM: tuple[Stage, ...] = (
    Stage("empty", 0, 0, "no obstacles: learn kinematics and the U corridor"),
    Stage("sparse", 4, 1, "a few obstacles: learn detection and avoidance"),
    Stage("full", 8, 2, "8 static + 2 random: the real competition"),
)


# --------------------------------------------------------------------------
# Geometry helpers
# --------------------------------------------------------------------------
# The U corridor centreline as a polyline: up the left leg, across the top,
# down the right leg. Arc length along it is the natural "progress" coordinate,
# which is what the rules mean by a "pass line" through an obstacle.
_CENTERLINE = [(30.0, 0.0), (30.0, 90.0), (150.0, 90.0), (150.0, 0.0)]


def _centerline_s(x: float, y: float) -> float:
    """Arc-length position (cm) of the nearest point on the U centreline."""
    best_d, best_s = math.inf, 0.0
    s0 = 0.0
    for (ax, ay), (bx, by) in zip(_CENTERLINE[:-1], _CENTERLINE[1:]):
        ex, ey = bx - ax, by - ay
        L2 = ex * ex + ey * ey
        t = 0.0 if L2 < 1e-12 else max(0.0, min(1.0, ((x - ax) * ex + (y - ay) * ey) / L2))
        px, py = ax + t * ex, ay + t * ey
        d = math.hypot(x - px, y - py)
        if d < best_d:
            best_d = d
            best_s = s0 + t * math.sqrt(L2)
        s0 += math.sqrt(L2)
    return best_s


def _wheel_points(x: float, y: float, th: float, base: float) -> list[tuple[float, float]]:
    """Contact points of the two drive wheels (lateral offset from the axle)."""
    c, s = math.cos(th), math.sin(th)
    h = base / 2.0
    # lateral is perpendicular to heading
    return [(x - h * s, y + h * c), (x + h * s, y - h * c)]


def _fully_off_tape(px: float, py: float) -> bool:
    """True if a wheel has left the map: outside the corridor and clear of tape.

    A wheel is only faulted when it is *fully* outside (the rules forgive a
    wheel still touching the tape).
    """
    return outside_map(px, py)


# --------------------------------------------------------------------------
# Environment
# --------------------------------------------------------------------------
class MicromouseEnv(gym.Env if _HAS_GYM else object):
    """A single Micromouse run (one of the two scored attempts)."""

    metadata = {"render_modes": ["rgb_array"], "render_fps": 50}

    def __init__(
        self,
        layout: Layout | None = None,
        stage: int = 0,
        dt: float = 0.02,
        max_steps: int = 3000,
        weights: RewardWeights | None = None,
        randomize_start: bool = True,
        seed: int | None = None,
    ) -> None:
        super().__init__()
        if layout is None:
            from pathlib import Path

            layout = Layout.load(Path(__file__).resolve().parent / "layouts" / "demo.json")
        self.base_layout = layout
        self.stage_idx = stage
        self.stage = CURRICULUM[stage]
        self.dt = dt
        self.max_steps = max_steps
        self.W = weights or RewardWeights()
        self.randomize_start = randomize_start
        self._rng = np.random.default_rng(seed)
        self.p = P.DEFAULT

        n_obs = 18
        if _HAS_GYM:
            self.action_space = spaces.Box(-1.0, 1.0, shape=(2,), dtype=np.float32)
            self.observation_space = spaces.Box(
                -1.0, 1.0, shape=(n_obs,), dtype=np.float32
            )

        self.layout: Layout | None = None
        self.reset(seed=seed)

    # -- episode setup ----------------------------------------------------
    def _sample_layout(self) -> Layout:
        """Build the obstacle set for this episode from the current stage."""
        L = Layout(
            name=f"{self.stage.name}",
            static_obstacles=list(self.base_layout.static_obstacles),
            random_zones=dict(self.base_layout.random_zones),
        )
        # trim / draw to the stage counts
        k = self.stage.n_static
        if k < len(L.static_obstacles):
            idx = self._rng.choice(len(L.static_obstacles), size=k, replace=False)
            L.static_obstacles = [L.static_obstacles[i] for i in sorted(idx)]
        elif k > len(L.static_obstacles):
            # pad by re-drawing extra static cubes from the random zones
            extra = list(L.random_zones.get("A", [])) + list(L.random_zones.get("B", []))
            self._rng.shuffle(extra)
            from .arena import Obstacle

            for (x, y) in extra[: k - len(L.static_obstacles)]:
                L.static_obstacles.append(Obstacle(x, y, A.OBSTACLE_SIZE, "static"))

        n = self.stage.n_random
        L.random_obstacles = L.sample_random(self._rng)[:n]
        return L

    def reset(self, *, seed: int | None = None, options: dict | None = None):
        if seed is not None:
            self._rng = np.random.default_rng(seed)
        self.layout = self._sample_layout()

        sx, sy, sth = A.START
        if self.randomize_start:
            sx += float(self._rng.uniform(-3.0, 3.0))
            sy += float(self._rng.uniform(0.0, 4.0))
            sth += float(self._rng.uniform(-4.0, 4.0))
        self.x, self.y, self.th = sx, sy, math.radians(sth)
        self.v, self.w = 0.0, 0.0
        self.prev_action = np.zeros(2, dtype=np.float32)

        self.steps = 0
        self.time = 0.0
        self.violations = 0
        self.tape_flagged = [False, False]
        self.passed: set[int] = set()
        self.displaced: set[int] = set()
        self._prev_phi = self._potential()
        self.trail = [(self.x, self.y)]

        return self._obs(), {}

    # -- reward bookkeeping ----------------------------------------------
    def _potential(self) -> float:
        gx, gy = 150.0, 0.0
        d = math.hypot(self.x - gx, self.y - gy)
        return -d / self.p.diagonal

    def _obstacles(self):
        return self.layout.obstacles(include_random=True)

    def _check_passes(self) -> float:
        """Award points for every obstacle the whole body has now passed.

        Pass line = the plane through the obstacle's far edge, perpendicular to
        the corridor. In arc-length terms the robot's *rear* must be past the
        obstacle's far edge (rules: "dau xe da qua ma duoi chua qua thi chua
        tinh" - the nose being past is not enough).
        """
        reward = 0.0
        s_robot = _centerline_s(self.x, self.y)
        rear_margin = self.p.robot_length / 2.0
        for k, ob in enumerate(self._obstacles()):
            if k in self.passed or k in self.displaced:
                continue
            far_edge_s = _centerline_s(ob.x, ob.y) + ob.size / 2.0
            if s_robot - rear_margin > far_edge_s:
                self.passed.add(k)
                reward += (
                    self.W.random_pass if ob.kind == "random" else self.W.static_pass
                )
        return reward

    def _check_collisions(self) -> float:
        """Penalise touching / displacing a cube; mark it as no longer scoreable."""
        reward = 0.0
        hl, hw = self.p.robot_length / 2.0, self.p.robot_width / 2.0
        c, s = math.cos(self.th), math.sin(self.th)
        pts = [(-hl, -hw), (hl, -hw), (hl, hw), (-hl, hw)]
        corners = [(self.x + px * c - py * s, self.y + px * s + py * c) for px, py in pts]
        for k, ob in enumerate(self._obstacles()):
            x0, y0, x1, y1 = ob.rect
            hit = any(x0 <= px <= x1 and y0 <= py <= y1 for px, py in corners)
            if not hit:
                continue
            if k in self.displaced:
                continue
            # treat any body-overlap as a knock: cube loses its points and we pay
            self.displaced.add(k)
            reward += self.W.displace_penalty
        return reward

    def _check_tape(self) -> float:
        reward = 0.0
        for wi, (px, py) in enumerate(_wheel_points(self.x, self.y, self.th, self.p.wheel_base)):
            off = _fully_off_tape(px, py)
            if off and not self.tape_flagged[wi]:
                self.tape_flagged[wi] = True
                self.violations += 1
                reward += self.W.tape_penalty
            elif not off:
                self.tape_flagged[wi] = False
        return reward

    # -- step -------------------------------------------------------------
    def step(self, action):
        a = np.clip(np.asarray(action, dtype=np.float32), -1.0, 1.0)
        v_des = float(a[0]) * self.p.v_max
        w_des = float(a[1]) * self.p.w_max

        # rate-limit linear acceleration
        dv = v_des - self.v
        dv = max(-self.p.a_max * self.dt, min(self.p.a_max * self.dt, dv))
        self.v += dv
        self.w = w_des

        self.x += self.v * math.cos(self.th) * self.dt
        self.y += self.v * math.sin(self.th) * self.dt
        self.th = math.atan2(
            math.sin(self.th + self.w * self.dt), math.cos(self.th + self.w * self.dt)
        )
        self.trail.append((self.x, self.y))
        self.steps += 1
        self.time += self.dt

        reward = 0.0
        reward += self._check_passes()
        reward += self._check_collisions()
        reward += self._check_tape()

        # potential-based shaping
        phi = self._potential()
        reward += self.W.shape_scale * (phi - self._prev_phi)
        self._prev_phi = phi

        # regularisers
        reward += self.W.step_penalty
        reward += self.W.action_penalty * float(np.abs(a - self.prev_action).sum())
        self.prev_action = a

        terminated = False
        truncated = False

        # --- terminal: goal (whole body across the goal line) ---
        gx0, gx1 = A.GOAL_OPENING
        if self.y <= 0.0 and gx0 <= self.x <= gx1:
            # require the rear to be past the line too
            rear_y = self.y - (self.p.robot_length / 2.0) * math.sin(self.th)
            if rear_y <= 0.0:
                reward += self.W.goal
                speed = max(0.0, (self.W.speed_t_max - self.time) / self.W.speed_div)
                reward += speed
                if self.violations == 0:
                    reward += self.W.clean
                terminated = True

        # --- terminal: left the map or entered the forbidden block ---
        if not terminated:
            fx0, fy0, fx1, fy1 = A.FORBIDDEN
            if fx0 <= self.x <= fx1 and fy0 <= self.y <= fy1:
                # driving through the centre block counts as leaving the map
                reward += self.W.out_of_map
                terminated = True
            elif outside_map(self.x, self.y):
                reward += self.W.out_of_map
                terminated = True

        if self.steps >= self.max_steps:
            truncated = True

        info = {
            "time": self.time,
            "passed": len(self.passed),
            "violations": self.violations,
            "displaced": len(self.displaced),
            "x": self.x,
            "y": self.y,
        }
        return self._obs(), float(reward), terminated, truncated, info

    # -- observation ------------------------------------------------------
    def _obs(self) -> np.ndarray:
        p = self.p
        obs = [
            self.x / p.arena_w,
            self.y / p.arena_h,
            math.sin(self.th),
            math.cos(self.th),
            self.v / p.v_max,
            self.w / p.w_max,
        ]
        tof = tof_readings(_Pose(self.x, self.y, self.th), self._obstacles())
        for ang in p.tof_angles_deg:
            from .sensors import TOF_ANGLES

            label = dict(TOF_ANGLES)[ang]
            obs.append(min(tof[label], TOF_MAX_RANGE) / TOF_MAX_RANGE)

        from .sensors import line_sensors

        obs.extend(1.0 if b else 0.0 for b in line_sensors(_Pose(self.x, self.y, self.th), p.line_offsets_cm))

        # goal vector in the body frame + distance
        gx, gy = 150.0, 0.0
        dx, dy = gx - self.x, gy - self.y
        c, s = math.cos(self.th), math.sin(self.th)
        bx = dx * c + dy * s
        by = -dx * s + dy * c
        obs.extend([bx / p.diagonal, by / p.diagonal, math.hypot(dx, dy) / p.diagonal])

        return np.asarray(obs, dtype=np.float32)

    # -- misc -------------------------------------------------------------
    def set_stage(self, stage: int) -> None:
        self.stage_idx = stage
        self.stage = CURRICULUM[stage]

    def render(self):  # pragma: no cover - optional
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt

        from . import plot as PL

        fig, ax = PL.new_fig(self.layout, title=f"stage={self.stage.name}")
        PL.draw_path(ax, self.trail, color=PL.TRAIL_COLOR, label="trail")
        PL.draw_robot(ax, _Pose(self.x, self.y, self.th))
        fig.canvas.draw()
        img = np.asarray(fig.canvas.buffer_rgba())[:, :, :3]
        plt.close(fig)
        return img


class _Pose:
    """Minimal pose object for the sensor helpers (they only read x, y, th)."""

    __slots__ = ("x", "y", "th")

    def __init__(self, x: float, y: float, th: float) -> None:
        self.x, self.y, self.th = x, y, th


# --------------------------------------------------------------------------
# Smoke test
# --------------------------------------------------------------------------
if __name__ == "__main__":
    from pathlib import Path

    here = Path(__file__).resolve().parent
    layout = Layout.load(here / "layouts" / "demo.json")

    for si, st in enumerate(CURRICULUM):
        env = MicromouseEnv(layout=layout, stage=si, seed=0)
        obs, _ = env.reset(seed=0)
        total = 0.0
        for _ in range(50):
            obs, r, term, trunc, info = env.step(env.action_space.sample())
            total += r
            if term or trunc:
                break
        print(
            f"stage {si} ({st.name:6s}) obs={obs.shape} "
            f"steps={env.steps} return={total:7.2f} "
            f"obstacles={len(env._obstacles())}"
        )
    print("env.py smoke test OK")
