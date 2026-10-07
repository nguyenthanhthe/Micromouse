"""Train a PPO policy on the Micromouse environment (Stable-Baselines3).

    python -m sim.rl_train --stage 0 --steps 200000
    python -m sim.rl_train --stage 2 --steps 1000000

The curriculum is meant to be run in order (0 -> 1 -> 2). Checkpoints and the
TensorBoard log land in sim/rl_out/.

This is an offline experiment: it never touches the board or the firmware. A
trained policy is only useful if it is then distilled into a small network the
STM32F401 can run, or used to tune the classical controller. See
docs/ML_REWARD_DESIGN.md for that discussion.
"""

from __future__ import annotations

import argparse
from pathlib import Path

from .arena import Layout
from .env import CURRICULUM, MicromouseEnv


def make_env(stage: int, seed: int = 0):
    here = Path(__file__).resolve().parent
    layout = Layout.load(here / "layouts" / "demo.json")

    def _init():
        env = MicromouseEnv(layout=layout, stage=stage, seed=seed)
        return env

    return _init


def main() -> None:
    ap = argparse.ArgumentParser(description="Train PPO on the Micromouse env")
    ap.add_argument("--stage", type=int, default=0, choices=[0, 1, 2])
    ap.add_argument("--steps", type=int, default=200_000)
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--out", type=str, default="sim/rl_out")
    ap.add_argument("--n-envs", type=int, default=4)
    args = ap.parse_args()

    try:
        from stable_baselines3 import PPO
        from stable_baselines3.common.vec_env import SubprocVecEnv, DummyVecEnv
        from stable_baselines3.common.monitor import Monitor
    except Exception as e:  # pragma: no cover
        raise SystemExit(
            "stable-baselines3 is required for training (it is installed here):\n  " + str(e)
        )

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    def mk():
        return Monitor(make_env(args.stage, args.seed)())

    if args.n_envs > 1:
        try:
            venv = SubprocVecEnv([mk for _ in range(args.n_envs)])
        except Exception:
            venv = DummyVecEnv([mk for _ in range(args.n_envs)])
    else:
        venv = DummyVecEnv([mk])

    model = PPO(
        "MlpPolicy",
        venv,
        verbose=1,
        seed=args.seed,
        n_steps=1024,
        batch_size=256,
        gamma=0.995,
        gae_lambda=0.95,
        ent_coef=0.005,
        learning_rate=3e-4,
        tensorboard_log=str(out / "tb"),
    )
    model.learn(total_timesteps=args.steps, progress_bar=False)
    ckpt = out / f"ppo_stage{args.stage}_{args.steps}.zip"
    model.save(str(ckpt))
    print(f"saved {ckpt}")


if __name__ == "__main__":
    main()
