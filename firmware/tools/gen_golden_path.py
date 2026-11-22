"""Offline generator for the Run-2 trajectory (firmware/xe/du_lieu_duong_di.c).

The static map is published with the rules, so the route through the 17 fixed
cubes is planned here with the simulator's own solver (sim/solver.py) - the
firmware drives exactly the path the simulator scores. The table is written in
the START frame: (0, 0) is the axle centre where the car stands when START is
pressed, +Y straight ahead. The script prints where on the start line that is.

    python firmware/tools/gen_golden_path.py [--layout sim/layouts/official_2026-10-12.json]

Re-run it (then rebuild and flash) whenever the layout or sim/params.py changes.

With --taught FILE the route comes from a path driven by pad in lap 1 (hub command
`path pull`) instead of the solver. It passes the same clearance checks and must
also finish in the simulator, otherwise no file is written. Run the script again
without --taught to go back to the solver's path.
"""

from __future__ import annotations

import argparse
import json
import math
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from sim import arena as A  # noqa: E402
from sim import params as P  # noqa: E402
from sim.planner import plan_route, resample  # noqa: E402
from sim.robot import Pose, body_corners  # noqa: E402
from sim.solver import RunConfig, golden_route, simulate  # noqa: E402

STEP_CM = 2.0            # spacing of the stored path points
V_TABLE_MAX = 45.0       # cm/s, cap of the stored curvature speed limit
BRANCH_CM = 25.0         # bypass leaves the golden path this far before the cube
BRANCH_MAX_APPROACH_CM = 12.0   # spot further than this from the path never blocks it
TAUGHT_RADIUS_CM = 8.5   # clearance the detours around a random cube aim for
TAUGHT_REVERSE_DEG = 120.0      # a sharper corner between 2 cm steps means the car backed up
TAUGHT_SIM_CMS = 15.0    # the taught path must finish in the simulator at this speed


def smooth(pts, half_window, passes=2):
    """Moving average on a 1 cm polyline; both ends stay pinned."""
    for _ in range(passes):
        n = len(pts)
        new = []
        for i in range(n):
            w = min(half_window, i, n - 1 - i)
            xs = [p[0] for p in pts[i - w : i + w + 1]]
            ys = [p[1] for p in pts[i - w : i + w + 1]]
            new.append((sum(xs) / len(xs), sum(ys) / len(ys)))
        pts = new
    return pts


def dist_point_rect(p, r):
    dx = max(r[0] - p[0], 0.0, p[0] - r[2])
    dy = max(r[1] - p[1], 0.0, p[1] - r[3])
    return math.hypot(dx, dy)


def curvature(pts, i, k=2):
    a, b, c = pts[max(0, i - k)], pts[i], pts[min(len(pts) - 1, i + k)]
    area2 = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    d = math.dist(a, b) * math.dist(b, c) * math.dist(a, c)
    return 0.0 if d < 1e-9 else 2.0 * area2 / d


def checkpoints(pts):
    """Arc length (cm) of the pose right after the whole car crossed each part line.

    Rule 5: after a "chinh xe" the car goes back just behind the part line it
    last crossed completely. Line 0 is the start line, i.e. the start pose.
    """
    out = [0.0]
    i = 0
    for line in range(1, P.N_PARTS):
        while i < len(pts) - 1:
            a, b = pts[max(0, i - 1)], pts[min(len(pts) - 1, i + 1)]
            pose = Pose(pts[i][0], pts[i][1], math.atan2(b[1] - a[1], b[0] - a[0]))
            if min(A.progress(x, y) for x, y in body_corners(pose)) >= line:
                break
            i += 1
        out.append(i * STEP_CM)
    return out


def vmax_table(pts):
    """Curvature speed cap per point, same rule as the golden path table."""
    out = []
    for i in range(len(pts)):
        k = abs(curvature(pts, i))
        v = V_TABLE_MAX if k < 1e-6 else min(V_TABLE_MAX, math.sqrt(P.A_LAT / k))
        out.append(max(8, int(v)))
    return out


def plan_bypass(layout, k, golden_pts, radius):
    """Bypass route for spot k: the golden path, spliced from BRANCH_CM before
    the spot with a planner route that dodges the cube.

    Global replanning from the start line would pick a different corridor
    everywhere (up to 30 cm away from the golden path already 20 cm before
    the cube), so the tracker could not join it without a lateral jump. The
    splice keeps the shared prefix literally identical and starts the detour
    ~25 cm before the cube - inside the 15-25 cm window in which the forward
    ToF first sees it. Returns (points, radius) or (None, None).
    """
    cx, cy = layout.random_candidates[k]
    d = [math.hypot(x - cx, y - cy) for x, y in golden_pts]
    i0 = d.index(min(d))
    if d[i0] > BRANCH_MAX_APPROACH_CM:
        return list(golden_pts), radius        # cube never touches the path
    s_hit = i0 * STEP_CM
    s_branch = max(0.0, s_hit - BRANCH_CM)
    p_branch = golden_pts[int(round(s_branch / STEP_CM))]
    for r in [radius] + [x for x in (7.0, 6.5, 6.0, 5.5) if x < radius]:
        rt = plan_route(layout.with_random(k), include_random=True, radius=r, start_xy=p_branch)
        if rt is not None:
            prefix = [p for i, p in enumerate(golden_pts) if i * STEP_CM < s_branch]
            # The planner starts on a grid cell centre, so the splice can kink;
            # a light pass removes it without eating the cube clearance.
            return smooth(prefix + resample(rt["path"], STEP_CM), 3), r
    return None, None


def taught_route(path, start):
    """Route from a recording in the START frame. Returns (route, None) or (None, why)."""
    raw = [(x * 0.1 + start[0], y * 0.1 + start[1])
           for x, y in json.loads(Path(path).read_text(encoding="utf-8"))["points_mm"]]
    if len(raw) < 3:
        return None, "too few points"
    for i, (a, b, c) in enumerate(zip(raw, raw[1:], raw[2:])):
        turn = math.atan2(c[1] - b[1], c[0] - b[0]) - math.atan2(b[1] - a[1], b[0] - a[0])
        if abs(math.atan2(math.sin(turn), math.cos(turn))) > math.radians(TAUGHT_REVERSE_DEG):
            return None, f"the car backed up near ({b[0]:.0f},{b[1]:.0f}) cm: drive it again without reversing"
    end = Pose(*raw[-1], math.atan2(raw[-1][1] - raw[-2][1], raw[-1][0] - raw[-2][0]))
    if min(A.progress(x, y) for x, y in body_corners(end)) < P.N_PARTS:
        return None, f"it stops at ({end.x:.0f},{end.y:.0f}) cm: drive the whole car past the finish line"
    return {"path": resample(raw, 1.0), "radius": TAUGHT_RADIUS_CM}, None


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--layout", default=str(A.OFFICIAL_LAYOUT))
    ap.add_argument("--out", default=str(REPO / "firmware" / "xe" / "du_lieu_duong_di.c"))
    ap.add_argument("--min-cube-clearance", type=float, default=7.0,
                    help="cm, path centreline to cube face; below this the script fails")
    ap.add_argument("--min-tape-clearance", type=float, default=6.0,
                    help="cm, path centreline to the lane edge; below this the script fails")
    ap.add_argument("--taught", help="JSON from the hub command `path pull`, instead of the solver's route")
    ap.add_argument("--start", type=float, nargs=2, default=(19.5, -7.0), metavar=("X", "Y"),
                    help="arena cm of the axle where the recording started (--taught only)")
    args = ap.parse_args(argv)

    layout = A.Layout.load(args.layout)
    if args.taught:
        route, why = taught_route(args.taught, args.start)
        if route is None:
            print("FAILED: taught path rejected:", why)
            return 1
    else:
        route, table = golden_route(layout, "vote")
        if route is None:
            print("NO PATH through the static cubes:", table)
            return 1

    pts = resample(smooth(route["path"], half_window=4), STEP_CM)
    x0, y0 = pts[0]
    length = (len(pts) - 1) * STEP_CM
    cube = min(dist_point_rect(p, ob.rect) for p in pts for ob in layout.static_obstacles)
    tape = min(-A.outside_dist(*p) if A.outside_dist(*p) > 0.0 else
               min(d for d in (p[0], A.ARENA_W - p[0], A.ARENA_H - p[1],
                               dist_point_rect(p, A.FORBIDDEN)))
               for p in pts if p[1] >= 0.0)
    print(f"layout: {layout.name}  ({args.layout})")
    print(f"  route radius {route['radius']:.1f} cm, {len(pts)} points, {length:.0f} cm")
    print(f"  clearance of the centreline: cube face {cube:.1f} cm, lane edge {tape:.1f} cm")
    if cube < args.min_cube_clearance or tape < args.min_tape_clearance:
        print("FAILED: too tight; no file written.")
        return 1
    if args.taught:
        # Same tracker and scoring as sim.main, once per possible random cube.
        cfg = RunConfig(v_cruise=TAUGHT_SIM_CMS, line_guard=False)
        sim_route = {"path": resample(pts, 1.0), "radius": route["radius"]}
        for k in [None, *range(len(layout.random_candidates))]:
            r = simulate(layout.with_random(k), sim_route, cfg)
            print(f"  sim random cube {k}: finished {r['finished']}, displaced {r['displaced']}, "
                  f"wheel faults {r['wheel_faults']}")
            if not r["finished"] or r["displaced"] or r["wheel_faults"]:
                print("FAILED: the taught path does not run clean in the simulator; no file written.")
                return 1
    print(f"  PLACE THE CAR: axle centre {x0:.1f} cm from the left lane edge, nose "
          f"{-y0 - P.BODY_FRONT:.1f} cm behind the start line, pointing straight up the lane.")
    print(f"  -> that spot is (0, 0); arena = start frame + ({x0:.1f}, {y0:.1f}) cm")

    mm = lambda v: round(v * 10)
    rel = [(x - x0, y - y0) for x, y in pts]
    ck = checkpoints(pts)
    # Cubes in course order, for the host simulation and the telemetry overlay.
    statics = sorted(((ob.x, ob.y) for ob in layout.static_obstacles), key=lambda c: A.progress(*c))

    # One bypass route per Run-2 candidate spot; emitted below as g_duong_vong.
    bypasses = []
    for k in range(len(layout.random_candidates)):
        bpts, br = plan_bypass(layout, k, pts, route["radius"])
        if bpts is None:
            print(f"  bypass {k}: NO alternative route - entry falls back to the golden path")
            bypasses.append(None)
            continue
        bpts = resample(bpts, STEP_CM)
        bypasses.append({
            "pts": [(x - x0, y - y0) for x, y in bpts],
            "vmax": vmax_table(bpts),
            "ckpt": checkpoints(bpts),
            "radius": br,
        })
        clear = min(dist_point_rect(p, ob.rect) for p in bpts for ob in layout.obstacles(include_random=True))
        edge = min(-A.outside_dist(*p) if A.outside_dist(*p) > 0.0 else
                   min(d for d in (p[0], A.ARENA_W - p[0], A.ARENA_H - p[1],
                                   dist_point_rect(p, A.FORBIDDEN)))
                   for p in bpts if p[1] >= 0.0)
        if clear < 6.0 or edge < 6.0:
            print(f"  bypass {k}: WARNING tight - cube face {clear:.1f} cm, lane edge {edge:.1f} cm")
        print(f"  bypass {k} (spot {layout.random_candidates[k][0]:.0f},{layout.random_candidates[k][1]:.0f}): "
              f"radius {br:.1f} cm, {(len(bpts) - 1) * STEP_CM:.0f} cm, "
              f"cube face clearance {clear:.1f} cm, lane edge {edge:.1f} cm")

    L = []
    w = L.append
    w("/******************************************************************************")
    w(" * du_lieu_duong_di.c - DỮ LIỆU ĐƯỜNG ĐI TÍNH SẴN (do máy sinh ra)")
    w(" * Đường chính qua 17 khối + 4 đường vòng + toạ độ khối.")
    w(" * DO MÁY SINH bằng firmware/tools/gen_golden_path.py - KHÔNG sửa tay.")
    w(f" * Bố trí: {layout.name}, luật {P.RULES_VERSION}, bán kính cua {str(round(route['radius'], 1)).replace('.', ',')} cm.")
    w(f" * Hệ toạ độ xuất phát: (0, 0) = điểm ({x0:.1f}; {y0:.1f}) cm của sân, trục +Y hướng lên")
    w(" * theo nhánh xuất phát.")
    w(" ******************************************************************************/")
    w('#include "xe.h"')
    w("")
    w(f"const diem_duong_t g_goc_duong_tren_san = {{ {mm(x0)}, {mm(y0)} }};")
    w("")
    w(f"const uint8_t g_so_khoi_co_dinh = {len(statics)}U;")
    w("const diem_duong_t g_khoi_co_dinh[] = {")
    for x, y in statics:
        w(f"    {{ {mm(x - x0)}, {mm(y - y0)} }},")
    w("};")
    w("")
    w("static const diem_duong_t diem[] = {")
    for i in range(0, len(rel), 6):
        w("    " + " ".join(f"{{{mm(p[0])},{mm(p[1])}}}," for p in rel[i : i + 6]))
    w("};")
    vs = vmax_table(pts)
    w("static const uint8_t toc_do_max[] = {")
    for i in range(0, len(vs), 20):
        w("    " + ",".join(str(v) for v in vs[i : i + 20]) + ",")
    w("};")
    w(f"const uint8_t g_so_moc_duong = {len(ck)}U;")
    w("static const uint16_t moc[] = {")
    for i in range(0, len(ck), 12):
        w("    " + " ".join(f"{mm(c)}," for c in ck[i : i + 12]))
    w("};")
    w("")
    w(f"const duong_t g_duong_chinh = {{ diem, toc_do_max, moc, {len(pts)}U, {mm(STEP_CM)}U }};")
    w("")

    # Run-2 candidate spots (start frame) and one pre-computed bypass route
    # per spot. may_trang_thai.c matches an unexplained forward ToF return
    # against the spots and swaps the tracker onto g_duong_vong[k] while rolling.
    w(f"const uint8_t g_so_duong_vong = {len(layout.random_candidates)}U;")
    w("const diem_duong_t g_vi_tri_boc_tham[] = {")
    for x, y in layout.random_candidates:
        w(f"    {{ {mm(x - x0)}, {mm(y - y0)} }},")
    w("};")
    w("")
    for k, bp in enumerate(bypasses):
        if bp is None:
            continue
        w(f"static const diem_duong_t dv{k}_diem[] = {{")
        for i in range(0, len(bp["pts"]), 6):
            w("    " + " ".join(f"{{{mm(p[0])},{mm(p[1])}}}," for p in bp["pts"][i : i + 6]))
        w("};")
        w(f"static const uint8_t dv{k}_toc_do_max[] = {{")
        for i in range(0, len(bp["vmax"]), 20):
            w("    " + ",".join(str(v) for v in bp["vmax"][i : i + 20]) + ",")
        w("};")
        w(f"static const uint16_t dv{k}_moc[] = {{")
        for i in range(0, len(bp["ckpt"]), 12):
            w("    " + " ".join(f"{mm(c)}," for c in bp["ckpt"][i : i + 12]))
        w("};")
        w("")
    w("const duong_t g_duong_vong[] = {")
    for k, bp in enumerate(bypasses):
        if bp is None:
            w(f"    {{ diem, toc_do_max, moc, {len(pts)}U, {mm(STEP_CM)}U }},   /* vị trí {k}: không có đường, dùng đường chính */")
        else:
            w(f"    {{ dv{k}_diem, dv{k}_toc_do_max, dv{k}_moc, {len(bp['pts'])}U, {mm(STEP_CM)}U }},")
    w("};")
    w("")

    Path(args.out).write_text("\n".join(L), encoding="utf-8", newline="\n")
    print(f"  checkpoints (cm): {' '.join(f'{c:.0f}' for c in ck)}")
    print(f"  slowest point {min(vs)} cm/s")
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
