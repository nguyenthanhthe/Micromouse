"""Offline generator for the Run-2 trajectory (firmware/navigation/golden_path_data.c).

The static map is published with the rules, so the route through the 17 fixed
cubes is planned here with the simulator's own solver (sim/solver.py) - the
firmware drives exactly the path the simulator scores. The table is written in
the START frame: (0, 0) is the axle centre where the car stands when START is
pressed, +Y straight ahead. The script prints where on the start line that is.

    python firmware/tools/gen_golden_path.py [--layout sim/layouts/official_2026-10-12.json]

Re-run it (then rebuild and flash) whenever the layout or sim/params.py changes.
"""

from __future__ import annotations

import argparse
import math
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))

from sim import arena as A  # noqa: E402
from sim import params as P  # noqa: E402
from sim.planner import resample  # noqa: E402
from sim.robot import Pose, body_corners  # noqa: E402
from sim.solver import golden_route  # noqa: E402

STEP_CM = 2.0            # spacing of the stored path points
V_TABLE_MAX = 45.0       # cm/s, cap of the stored curvature speed limit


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


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--layout", default=str(A.OFFICIAL_LAYOUT))
    ap.add_argument("--out", default=str(REPO / "firmware" / "navigation" / "golden_path_data.c"))
    ap.add_argument("--min-cube-clearance", type=float, default=7.0,
                    help="cm, path centreline to cube face; below this the script fails")
    ap.add_argument("--min-tape-clearance", type=float, default=6.0,
                    help="cm, path centreline to the lane edge; below this the script fails")
    args = ap.parse_args(argv)

    layout = A.Layout.load(args.layout)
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
    print(f"  PLACE THE CAR: axle centre {x0:.1f} cm from the left lane edge, nose "
          f"{-y0 - P.BODY_FRONT:.1f} cm behind the start line, pointing straight up the lane.")
    print(f"  -> that spot is (0, 0); arena = start frame + ({x0:.1f}, {y0:.1f}) cm")

    mm = lambda v: round(v * 10)
    rel = [(x - x0, y - y0) for x, y in pts]
    ck = checkpoints(pts)
    # Cubes in course order, for the host simulation and the telemetry overlay.
    statics = sorted(((ob.x, ob.y) for ob in layout.static_obstacles), key=lambda c: A.progress(*c))

    L = []
    w = L.append
    w("/* GENERATED by firmware/tools/gen_golden_path.py - do not edit by hand.")
    w(f" * layout: {layout.name}, rules {P.RULES_VERSION}, route radius {route['radius']:.1f} cm")
    w(f" * start frame: (0, 0) = arena ({x0:.1f}, {y0:.1f}) cm, +Y up the start leg")
    w(" */")
    w('#include "golden_path.h"')
    w("")
    w(f"const path_pt_t g_path_origin_arena = {{ {mm(x0)}, {mm(y0)} }};")
    w("")
    w(f"const uint8_t g_static_cube_count = {len(statics)}U;")
    w("const path_pt_t g_static_cubes[] = {")
    for x, y in statics:
        w(f"    {{ {mm(x - x0)}, {mm(y - y0)} }},")
    w("};")
    w("")
    w("static const path_pt_t pts[] = {")
    for i in range(0, len(rel), 6):
        w("    " + " ".join(f"{{{mm(p[0])},{mm(p[1])}}}," for p in rel[i : i + 6]))
    w("};")
    vs = []
    for i in range(len(pts)):
        k = abs(curvature(pts, i))
        v = V_TABLE_MAX if k < 1e-6 else min(V_TABLE_MAX, math.sqrt(P.A_LAT / k))
        vs.append(max(8, int(v)))
    w("static const uint8_t vmax[] = {")
    for i in range(0, len(vs), 20):
        w("    " + ",".join(str(v) for v in vs[i : i + 20]) + ",")
    w("};")
    w(f"const uint8_t g_path_num_checkpoints = {len(ck)}U;")
    w("static const uint16_t ckpt[] = {")
    for i in range(0, len(ck), 12):
        w("    " + " ".join(f"{mm(c)}," for c in ck[i : i + 12]))
    w("};")
    w("")
    w(f"const path_t g_golden_path = {{ pts, vmax, ckpt, {len(pts)}U, {mm(STEP_CM)}U }};")
    w("")

    Path(args.out).write_text("\n".join(L), encoding="utf-8", newline="\n")
    print(f"  checkpoints (cm): {' '.join(f'{c:.0f}' for c in ck)}")
    print(f"  slowest point {min(vs)} cm/s")
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
