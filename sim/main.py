"""Map solver for the official arena (rules 12/10/2026).

    python -m sim.main                 # plan, run all 4 cube draws, Monte-Carlo
    python -m sim.main --quick         # skip the Monte-Carlo and the speed sweep
    python -m sim.main --scan          # also test a cube on every 5 cm spot of tiles 4-5

Outputs go to sim/out/: figures, summary.json and golden_path.json (waypoints
in cm, 1 cm apart, ready for firmware/tools).
"""

from __future__ import annotations

import argparse
import json
import math
import sys
import time
from pathlib import Path

import matplotlib.pyplot as plt

from . import arena as A
from . import params as P
from . import plot as PL
from .robot import Pose
from .rules import max_score
from .solver import RunConfig, golden_route, monte_carlo, simulate


def _fmt_table(table) -> str:
    return "  ".join(f"r={r:.1f}:{'kín' if ln is None else f'{ln:.0f}cm'}" for r, ln in table)


def _row(tag: str, r: dict) -> str:
    t = "  —  " if r["time"] is None else f"{r['time']:5.1f}"
    return (f"  {tag:<22} điểm {r['score']:6.1f} | về đích {'có ' if r['finished'] else 'KHÔNG'} "
            f"t={t}s | vật {r['cubes_passed']:2d}/{r['n_cubes']} | xô {r['displaced']} | "
            f"bánh ra vạch {r['wheel_faults']} | ITR1502 kích {r['guard_hits']} | "
            f"khe nhỏ nhất {r['min_clearance']:4.1f} cm")


def _figure(layout, route, res, title: str, out: Path) -> None:
    fig, ax = PL.new_fig(layout, title)
    if route is not None:
        PL.draw_grid(ax, route["grid"])
        PL.draw_path(ax, route["path"], label=f"Golden path (cách khối ≥ {route['radius']:.1f} cm)")
        p0 = route["path"][0]
        PL.draw_robot(ax, Pose(p0[0], p0[1], math.radians(A.START[2])), tof=True)
    if res is not None:
        if res["path"] is not (route or {}).get("path"):
            PL.draw_path(ax, res["path"], color="#12a150", label="Đường sau khi floodfill lại", ls="--")
        PL.draw_trail(ax, res["trail"])
        PL.draw_footprints(ax, res["trail"])
        PL.draw_robot(ax, res["final_pose"], color="#d02020", alpha=0.6)
    ax.legend(loc="upper right", fontsize=8, framealpha=0.9)
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    plt.close(fig)


def scan_random(layout, route, cfg, out_dir: Path) -> dict:
    """Put the random cube on every free 5 cm lattice spot of tiles 4 and 5."""
    spots = []
    for x in range(125, 180, 5):
        for y in range(5, 120, 5):
            if any(abs(x - ob.x) < 10 and abs(y - ob.y) < 10 for ob in layout.static_obstacles):
                continue
            spots.append((float(x), float(y)))
    rows = []
    for x, y in spots:
        lay = A.Layout(layout.name, layout.static_obstacles, [(x, y)])
        r = simulate(lay.with_random(0), route, cfg)
        rows.append((x, y, r))
    ok = [q for q in rows if q[2]["finished"] and q[2]["displaced"] == 0]
    fig, ax = PL.new_fig(A.Layout(layout.name, layout.static_obstacles, []),
                         f"Quét vật ngẫu nhiên: {len(ok)}/{len(rows)} vị trí xe vẫn về đích sạch "
                         f"(v={cfg.v_cruise:.0f} cm/s)")
    PL.draw_path(ax, route["path"])
    for x, y, r in rows:
        good = r["finished"] and r["displaced"] == 0
        color = "#12a150" if good and r["found"] is not None else "#7fbf7f" if good else "#d02020"
        ax.plot(x, y, "s", ms=7, color=color, alpha=0.85, zorder=9)
    ax.plot([], [], "s", color="#12a150", label="về đích sạch, ToF xác nhận được khối")
    ax.plot([], [], "s", color="#7fbf7f", label="về đích sạch, khối không nằm trên đường")
    ax.plot([], [], "s", color="#d02020", label="xô khối / không về đích")
    ax.legend(loc="upper right", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_dir / "scan_random.png", dpi=120)
    plt.close(fig)
    bad = [(x, y) for x, y, r in rows if not (r["finished"] and r["displaced"] == 0)]
    print(f"  {len(ok)}/{len(rows)} vị trí: về đích sạch. Vị trí hỏng: {bad or 'không có'}")
    return {"tested": len(rows), "clean": len(ok), "failed_spots": bad}


def main(argv=None) -> int:
    for s in (sys.stdout, sys.stderr):
        if hasattr(s, "reconfigure"):
            s.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description="UET Micromouse map solver / simulator")
    ap.add_argument("--layout", default=str(A.OFFICIAL_LAYOUT))
    ap.add_argument("--out", default=str(Path(__file__).parent / "out"))
    ap.add_argument("--speed", type=float, default=P.V_CRUISE, help="cruise speed, cm/s")
    ap.add_argument("--mc", type=int, default=60, help="Monte-Carlo runs per speed")
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--quick", action="store_true", help="skip Monte-Carlo and speed sweep")
    ap.add_argument("--scan", action="store_true", help="scan every 5 cm spot for the random cube")
    args = ap.parse_args(argv)

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    layout = A.Layout.load(args.layout)
    p = P.DEFAULT
    summary: dict = {"rules": P.RULES_VERSION, "layout": layout.name}

    print(f"== Sân {layout.name}: {len(layout.static_obstacles)} vật tĩnh, "
          f"{len(layout.random_candidates)} vị trí bốc thăm "
          f"({'đã đo' if layout.candidates_measured else 'GIẢ ĐỊNH - chưa đo trên sàn'})")
    print(f"== Xe {p.robot_length:.1f} x {p.robot_width:.1f} cm | N20 {p.motor_rpm:.0f} rpm: "
          f"bánh tối đa {p.wheel_v_free:.1f} cm/s không tải, {p.wheel_v_max:.1f} cm/s có tải | "
          f"encoder {p.encoder_counts_per_wheel_rev:.0f} xung/vòng bánh")

    # ---- 1. routes ------------------------------------------------------
    print("\n[1] Golden path (bản đồ tĩnh đã công bố - biết trước khi chạy)")
    routes = {}
    for strat, name in (("vote", "tối ưu + ToF bỏ phiếu"), ("robust", "né cả 4 vị trí bốc thăm")):
        t0 = time.time()
        route, table = golden_route(layout, strat)
        routes[strat] = route
        print(f"  {name:<26} {_fmt_table(table)}")
        if route is None:
            print("    -> không có đường: 4 vị trí cùng lúc bịt kín làn")
            continue
        print(f"    -> chọn r={route['radius']:.1f} cm, dài {route['length']:.0f} cm, "
              f"đặt xe tại x={route['start_x']:.1f} cm ({time.time() - t0:.1f}s)")
        summary[f"route_{strat}"] = {"radius": route["radius"], "length": route["length"],
                                     "start_x": route["start_x"]}
    route = routes["vote"]
    if route is None:
        print("Không tìm được đường qua bản đồ tĩnh.")
        return 1
    (out_dir / "golden_path.json").write_text(json.dumps({
        "rules": P.RULES_VERSION, "units": "cm", "spacing_cm": 1.0,
        "start_pose": [route["path"][0][0], route["path"][0][1], A.START[2]],
        "clearance_radius_cm": route["radius"],
        "path": [[round(x, 2), round(y, 2)] for x, y in route["path"]],
    }), encoding="utf-8")

    # ---- 2. the four draws ----------------------------------------------
    print(f"\n[2] Lượt 2 - xe lý tưởng, v={args.speed:.0f} cm/s, từng vị trí bốc thăm")
    summary["run2"] = {}
    for strat in ("vote", "robust"):
        rt = routes[strat]
        if rt is None:
            continue
        cfg = RunConfig(v_cruise=args.speed, strategy=strat)
        print(f"  chiến lược {strat}:")
        for k in range(len(layout.random_candidates)):
            truth = layout.with_random(k)
            r = simulate(truth, rt, cfg)
            x, y = layout.random_candidates[k]
            print(_row(f"vị trí {k + 1} ({x:.0f},{y:.0f})", r))
            for e in r["events"]:
                if "floodfill" in e or "coi như" in e or "xô" in e or "ra hẳn" in e or "kẹt" in e:
                    print("      " + e)
            summary["run2"][f"{strat}_{k + 1}"] = {q: r[q] for q in (
                "score", "finished", "time", "cubes_passed", "displaced", "wheel_faults",
                "guard_hits", "min_clearance", "found")}
            if strat == "vote":
                _figure(truth, rt, r, f"LƯỢT 2 - vật ngẫu nhiên ở vị trí {k + 1}: "
                        f"{r['score']:.0f} điểm, {r['time'] or float('nan'):.1f} s "
                        f"(tối đa {max_score(layout, r['time'] or 240):.0f})",
                        out_dir / f"run2_case{k + 1}.png")
    r0 = simulate(layout.with_random(None), route, RunConfig(v_cruise=args.speed, strategy="robust"))
    _figure(layout, route, r0, f"GOLDEN PATH - {len(layout.static_obstacles)} vật tĩnh, "
            f"{route['length']:.0f} cm, {r0['time'] or float('nan'):.1f} s ở {args.speed:.0f} cm/s",
            out_dir / "golden_path.png")

    if args.scan:
        print("\n[2b] Quét vị trí vật ngẫu nhiên trên lưới 5 cm ở ô 4 và ô 5 (chiến lược vote)")
        summary["scan"] = scan_random(layout, route, RunConfig(v_cruise=args.speed), out_dir)

    if not args.quick:
        # ---- 3. speed sweep ---------------------------------------------
        print("\n[3] Tốc độ - động cơ N20 500 rpm cho phép chạy nhanh tới đâu (xe lý tưởng, vị trí 1)")
        summary["speed_sweep"] = []
        truth = layout.with_random(0)
        for v in (20.0, 28.0, 40.0, 55.0, 70.0):
            r = simulate(truth, route, RunConfig(v_cruise=v))
            sat = 100.0 * r["saturated"] / max(1, len(r["trail"]))
            print(_row(f"v={v:.0f} cm/s", r) + f" | bão hoà motor {sat:4.1f}%")
            summary["speed_sweep"].append({"v": v, "score": r["score"], "time": r["time"],
                                           "displaced": r["displaced"], "saturated_pct": sat,
                                           "min_clearance": r["min_clearance"]})

        # ---- 4. Monte-Carlo ---------------------------------------------
        print(f"\n[4] Monte-Carlo {args.mc} lượt/dòng, bốc thăm ngẫu nhiên. Sai số 1.0x = bánh 1%, "
              f"gyro 1% + 0.05°/s, đặt xe ±0.5 cm / ±1.5° (1 sigma)")
        summary["monte_carlo"] = []
        cases = [(v, 1.0, True) for v in (20.0, 28.0, 40.0, 55.0)]
        cases += [(args.speed, 0.5, True), (args.speed, 2.0, True), (args.speed, 1.0, False)]
        for v, scale, guard in cases:
            cfg = RunConfig(v_cruise=v, line_guard=guard)
            m = monte_carlo(layout, route, cfg, args.mc, args.seed, scale)
            print(f"  v={v:3.0f} cm/s sai số {scale:.1f}x LineGuard {'bật' if guard else 'tắt'}: "
                  f"về đích {100 * m['finish_rate']:5.1f}% | chạy sạch {100 * m['clean_rate']:5.1f}% | "
                  f"điểm TB {m['score_mean']:6.1f} (min {m['score_min']:5.1f}) | "
                  f"xô {m['displaced_per_run']:.2f}/lượt | bánh ra vạch {m['wheel_faults_per_run']:.2f}/lượt | "
                  f"lệch odometry cuối {m['est_error_mean']:.1f} cm")
            summary["monte_carlo"].append({"v": v, "err_scale": scale, "line_guard": guard, **m})

    (out_dir / "summary.json").write_text(json.dumps(summary, indent=2, ensure_ascii=False, default=str),
                                          encoding="utf-8")
    print(f"\nXong. Kết quả ở {out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
