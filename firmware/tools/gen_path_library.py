"""Offline generator for the 9-case trajectory library (Run 2).

Box A holds one random cube on spot 1/2/3, box B one on spot 4/5/6, so there are
exactly 3 x 3 = 9 arena configurations. For each one this script plans a path
with the simulator's planner (sim/planner.py), smooths and resamples it, checks
its clearance, and writes firmware/navigation/path_library_9cases_data.c.

    python firmware/tools/gen_path_library.py [--layout firmware/tools/layout_placeholder.json]

Re-run it (then rebuild and flash) whenever the layout file changes, e.g. after
Run 1 has measured the real static-cube positions.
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
from sim.grid import OccupancyGrid  # noqa: E402
from sim.planner import plan  # noqa: E402

STEP_CM = 2.0            # spacing of the stored path points
START_Y = -9.0           # axle position behind the start line (whole car behind it)
FINISH_OVERRUN = 22.0    # how far past the goal line the path ends (whole car across)
V_TABLE_MAX = 45.0       # cm/s, cap of the stored curvature speed limit
A_LAT = 60.0             # cm/s^2, lateral acceleration budget for the speed limit
CKPT_AFTER_CM = 15.0     # checkpoint sits this far past the closest approach to a cube
DIVERGE_CM = 1.5         # two paths count as "different" beyond this separation


def resample(pts, step):
    out = [pts[0]]
    carry = 0.0
    for a, b in zip(pts[:-1], pts[1:]):
        seg = math.dist(a, b)
        if seg < 1e-9:
            continue
        d = step - carry
        while d <= seg:
            t = d / seg
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
            d += step
        carry = seg - (d - step)
    if math.dist(out[-1], pts[-1]) > 0.25 * step:
        out.append(pts[-1])
    else:
        out[-1] = pts[-1]
    return out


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


def dist_point_seg(p, a, b):
    ex, ey = b[0] - a[0], b[1] - a[1]
    l2 = ex * ex + ey * ey
    if l2 < 1e-12:
        return math.dist(p, a)
    t = max(0.0, min(1.0, ((p[0] - a[0]) * ex + (p[1] - a[1]) * ey) / l2))
    return math.dist(p, (a[0] + t * ex, a[1] + t * ey))


def dist_point_path(p, path):
    return min(dist_point_seg(p, a, b) for a, b in zip(path[:-1], path[1:]))


def curvature(pts, i, k=2):
    a, b, c = pts[max(0, i - k)], pts[i], pts[min(len(pts) - 1, i + k)]
    area2 = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
    d = math.dist(a, b) * math.dist(b, c) * math.dist(a, c)
    return 0.0 if d < 1e-9 else 2.0 * area2 / d


def first_divergence(p, q):
    """Arc length (cm) along p where it first leaves q, or None if it never does."""
    for i, pt in enumerate(p):
        if dist_point_path(pt, q) > DIVERGE_CM:
            return i * STEP_CM
    return None


def make_layout(layout_d, randoms):
    return A.Layout.from_dict(
        {
            "name": layout_d["name"],
            "static_obstacles": layout_d["static_obstacles"],
            "random_obstacles": [{"x": r[0], "y": r[1]} for r in randoms],
        }
    )


def plan_leg(layout, start_xy, radius, margin):
    grid = OccupancyGrid(res=2.0, robot_radius=radius, extra_margin=margin).build(layout)
    return list(plan(grid, start_xy, (A.GOAL[0], 3.0))["path"])


def decision_index(pts, spots, sense_cm, i_min=0):
    """Index of the first point (>= i_min) that comes within sense_cm of a spot."""
    for i in range(i_min, len(pts)):
        if min(math.dist(pts[i], s) for s in spots) <= sense_cm:
            return i
    return len(pts) - 1


def build_paths(layout_d, radius, margin, sense_cm):
    """Plan the 9 trajectories so that they share one route for as long as possible.

    The robot can only tell the spots apart once it is close to a box, so the
    variants must not split early: all 9 follow the statics-only route up to
    the box-A decision point, the 3 variants of one A spot share their route up
    to the box-B decision point, and only then do they go their own way.
    Returns {(a, b): points} on a 1 cm polyline.
    """
    spots_a, spots_b = layout_d["box_a_spots"], layout_d["box_b_spots"]
    start = (A.START[0], START_Y)

    trunk = resample([start] + plan_leg(make_layout(layout_d, []), A.START[:2], radius, margin), 1.0)
    i_a = decision_index(trunk, spots_a, sense_cm)

    out = {}
    for a in range(3):
        leg = plan_leg(make_layout(layout_d, [spots_a[a]]), trunk[i_a], radius, margin)
        branch = resample(trunk[: i_a + 1] + leg, 1.0)
        i_b = decision_index(branch, spots_b, sense_cm, i_min=i_a + 1)
        for b in range(3):
            leg = plan_leg(make_layout(layout_d, [spots_a[a], spots_b[b]]), branch[i_b], radius, margin)
            pts = branch[: i_b + 1] + leg + [(A.GOAL[0], -FINISH_OVERRUN)]
            out[(a, b)] = pts
    return out


def finish_path(pts):
    pts = resample(pts, 1.0)
    pts = smooth(pts, half_window=5)
    return resample(pts, STEP_CM)


def clearances(pts, layout):
    cube = min(dist_point_rect(p, ob.rect) for p in pts for ob in layout.obstacles())
    tape = min(
        dist_point_seg(p, w[0], w[1]) for p in pts if p[1] >= 0.0 for w in A.tape_walls()
    )
    return cube, tape


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--layout", default=str(Path(__file__).parent / "layout_placeholder.json"))
    ap.add_argument("--out", default=str(REPO / "firmware" / "navigation" / "path_library_9cases_data.c"))
    ap.add_argument("--robot-radius", type=float, default=7.0, help="cm, planning inflation")
    ap.add_argument("--margin", type=float, default=2.0, help="cm, extra pad on the inflation")
    ap.add_argument("--sense-range", type=float, default=35.0,
                    help="cm, the variants split once the route is this close to a candidate spot")
    ap.add_argument("--min-cube-clearance", type=float, default=7.0,
                    help="cm, path centreline to cube face; below this the script fails")
    ap.add_argument("--min-tape-clearance", type=float, default=7.0,
                    help="cm, path centreline to tape centreline; below this the script fails")
    args = ap.parse_args(argv)

    layout_d = json.loads(Path(args.layout).read_text(encoding="utf-8"))
    spots_a, spots_b = layout_d["box_a_spots"], layout_d["box_b_spots"]
    if len(spots_a) != 3 or len(spots_b) != 3:
        raise SystemExit("layout needs exactly 3 box_a_spots and 3 box_b_spots")
    statics = [(o["x"], o["y"]) for o in layout_d["static_obstacles"]]

    paths = {}
    ok = True
    print(f"layout: {layout_d['name']}  ({args.layout})")
    try:
        raw = build_paths(layout_d, args.robot_radius, args.margin, args.sense_range)
    except ValueError as e:
        print(f"NO PATH: {e}")
        return 1
    print(" A B   points  length  cube-clr  tape-clr")
    for (a, b), pts in raw.items():
        pts = finish_path(pts)
        cube, tape = clearances(pts, make_layout(layout_d, [spots_a[a], spots_b[b]]))
        flag = ""
        if cube < args.min_cube_clearance or tape < args.min_tape_clearance:
            flag = "  <-- TOO TIGHT"
            ok = False
        print(f" {a + 1} {b + 4}   {len(pts):5d}  {(len(pts) - 1) * STEP_CM:6.0f}  "
              f"{cube:7.1f}  {tape:8.1f}{flag}")
        paths[(a, b)] = pts
    if not ok:
        print("FAILED: fix the layout or the inflation; no file written.")
        return 1

    # Checkpoints: the start, then one just past each static cube, in course order.
    ref = paths[(0, 0)]
    order = sorted(range(len(statics)),
                   key=lambda k: min(range(len(ref)), key=lambda i: math.dist(ref[i], statics[k])))
    n_ck = 1 + len(order)

    L = []
    w = L.append
    w("/* GENERATED by firmware/tools/gen_path_library.py - do not edit by hand.")
    w(f" * layout: {layout_d['name']}")
    w(" */")
    w('#include "path_library_9cases.h"')
    w("")
    w(f"const uint8_t g_path_num_checkpoints = {n_ck}U;")
    w("")
    for name, spots in (("g_box_a_spots", spots_a), ("g_box_b_spots", spots_b)):
        w(f"const path_pt_t {name}[PATH_SPOTS_PER_BOX] = {{")
        for s in spots:
            w(f"    {{ {round(s[0] * 10)}, {round(s[1] * 10)} }},")
        w("};")
        w("")
    w(f"const uint8_t g_static_cube_count = {len(statics)}U;")
    w("const path_pt_t g_static_cubes[] = {")
    for k in order:
        w(f"    {{ {round(statics[k][0] * 10)}, {round(statics[k][1] * 10)} }},")
    w("};")
    w("")

    print(" A B   commitA  commitB  (cm along the path)")
    meta = {}
    for (a, b), pts in paths.items():
        tag = f"{a}{b}"
        w(f"static const path_pt_t pts_{tag}[] = {{")
        for i in range(0, len(pts), 6):
            w("    " + " ".join(f"{{{round(p[0] * 10)},{round(p[1] * 10)}}}," for p in pts[i : i + 6]))
        w("};")
        vs = []
        for i in range(len(pts)):
            k = abs(curvature(pts, i))
            v = V_TABLE_MAX if k < 1e-6 else min(V_TABLE_MAX, math.sqrt(A_LAT / k))
            vs.append(max(8, int(v)))
        w(f"static const uint8_t vmax_{tag}[] = {{")
        for i in range(0, len(vs), 20):
            w("    " + ",".join(str(v) for v in vs[i : i + 20]) + ",")
        w("};")

        length = (len(pts) - 1) * STEP_CM
        div_a = [first_divergence(pts, paths[(a2, b)]) for a2 in range(3) if a2 != a]
        div_b = [first_divergence(pts, paths[(a, b2)]) for b2 in range(3) if b2 != b]
        ca = min([d for d in div_a if d is not None], default=length)
        cb = min([d for d in div_b if d is not None], default=length)
        print(f" {a + 1} {b + 4}   {ca:7.0f}  {cb:7.0f}")

        ck = [0.0]
        for k in order:
            i_close = min(range(len(pts)), key=lambda i: math.dist(pts[i], statics[k]))
            ck.append(min(length, i_close * STEP_CM + CKPT_AFTER_CM))
        w(f"static const uint16_t ckpt_{tag}[] = {{ " + ", ".join(str(round(c * 10)) for c in ck) + " };")
        w("")
        meta[(a, b)] = (len(pts), ca, cb)

    w("const path_t g_path_lib[PATH_SPOTS_PER_BOX][PATH_SPOTS_PER_BOX] = {")
    for a in range(3):
        w("    {")
        for b in range(3):
            n, ca, cb = meta[(a, b)]
            tag = f"{a}{b}"
            w(f"        {{ pts_{tag}, vmax_{tag}, ckpt_{tag}, {n}U, {round(STEP_CM * 10)}U, "
              f"{round(ca * 10)}U, {round(cb * 10)}U }},")
        w("    },")
    w("};")
    w("")

    Path(args.out).write_text("\n".join(L), encoding="utf-8", newline="\n")
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
