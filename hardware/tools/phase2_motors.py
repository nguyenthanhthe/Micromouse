#!/usr/bin/env python3
"""Phase 2 — validate & install the motor-pair plan (PLAN §4 Phase 2; §3 B.Cu
strap deviations D-MOT-1..4, four short straps re-entered by vias).

The pocket has no planar single-layer solution (J7 south -> J2 rows 3/5, J8
north -> J2 rows 7/9 share the west channel and inter-column gap).  Geometry
below is hand-derived from real pad centres; every polyline/via is validated
analytically against ALL copper with KiCad's model:

  * same-layer pad: copper rect; cross-layer PTH: drill-hole rect
  * required clearance = max(class of both nets) + 0.03 guard
  * via ring 0.6 dia (0.30), track 0.80
  * Edge.Cuts inner-stroke convention (centre - 0.075), 0.5 + w/2 + guard
  * M2 holes 1.5 + w/2 + guard
  * same-net copper exempt (its own pads/vias/segments), other-plan MOT pads
    still obstacles (they will be installed too)

Usage: python.exe phase2_motors.py [--apply]
PASS + --apply: purge MOT_* copper, install everything, save.
"""
import argparse
import math
import sys

import pcbnew

sys.path.insert(0, __file__.rsplit("/", 1)[0].replace("\\", "/"))
import mouse_route as M  # noqa: E402

BOARD = "hardware/Mircomouse.kicad_pcb"
W = 0.80
GUARD = 0.03
VIA_R = 0.30
F, B = "F.Cu", "B.Cu"
MOT_NETS = ["MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N"]

PLAN = {
    "MOT_L_P": {
        "chains": [
            (F, [(116.08, 104.98), (117.14, 104.98), (117.70, 104.42),
                 (117.70, 103.36), (119.94, 101.12), (121.22, 101.12),
                 (123.90, 98.44), (123.90, 93.31), (122.40, 93.31)]),
        ],
        "vias": [],
    },
    "MOT_L_N": {
        "chains": [
            (F, [(116.08, 117.68), (117.70, 116.06), (117.70, 107.70),
                 (120.72, 107.70), (120.72, 102.42), (119.72, 101.42),
                 (119.72, 96.90), (120.77, 95.85), (122.40, 95.85)]),
        ],
        "vias": [(119.72, 96.90)],
    },
    "MOT_R_P": {
        "chains": [
            (F, [(115.94, 77.69), (113.00, 77.69), (112.55, 78.14),
                 (112.55, 102.47), (118.02, 107.94), (118.02, 108.74),
                 (120.32, 108.74), (120.70, 109.12), (120.70, 109.38),
                 (121.32, 110.00), (124.60, 110.00), (125.94, 108.66),
                 (125.94, 97.64), (127.20, 97.64), (127.20, 96.40),
                 (126.20, 95.40), (125.87, 95.40), (124.87, 94.40),
                 (124.87, 94.16), (127.20, 94.16)]),
            (B, [(127.20, 94.16), (127.20, 98.39), (122.40, 98.39)]),
        ],
        "vias": [(127.20, 94.16), (127.20, 98.39)],
    },
    "MOT_R_N": {
        "chains": [
            (F, [(115.94, 90.39), (114.50, 88.95), (114.50, 76.94),
                 (115.04, 76.40), (117.66, 76.40), (119.50, 78.24),
                 (119.50, 102.47), (121.00, 102.47), (121.00, 100.31),
                 (120.62, 99.93), (120.62, 99.17), (120.06, 98.61),
                 (119.68, 98.61), (119.68, 100.49), (119.20, 100.97),
                 (119.20, 101.45), (120.75, 103.00), (122.40, 103.00),
                 (122.40, 100.93)]),
        ],
        "vias": [(121.00, 100.31), (119.68, 100.49), (120.75, 103.00)],
    },
}


# --------------------------------------------------------------------------- #
def class_clr(nc, net):
    return nc.get(net, ("Default", 0.25, 0.25))[2]


def pad_drill(pad):
    ds = pad.GetDrillSize()
    if not ds:
        return 0.0
    d = pcbnew.ToMM(max(ds.x, ds.y))
    if d > 0:
        return d
    return pcbnew.ToMM(ds.x)


# item = (kind, layer, v1, v2, v3, v4, v5, net)
#   pad: cx, cy, w, h, drill ; seg: x1, y1, x2, y2, width ; via: x, y, -, -, -
def build_items(board, include_old_mot=False):
    items = []
    for fp in board.GetFootprints():
        for pad in fp.Pads():
            net = pad.GetNetname()
            pos = pad.GetPosition()
            cx, cy = M.mm(pos.x), M.mm(pos.y)
            sz = pad.GetSize()
            w, h = M.mm(sz.x), M.mm(sz.y)
            d = pad_drill(pad)
            onf = pad.IsOnLayer(pcbnew.F_Cu)
            onb = pad.IsOnLayer(pcbnew.B_Cu)
            if onf:
                items.append(("pad", F, cx, cy, w, h, d, net))
            if onb:
                items.append(("pad", B, cx, cy, w, h, d, net))
    for t in board.GetTracks():
        net = t.GetNetname()
        if net in MOT_NETS and not include_old_mot:
            continue
        if isinstance(t, pcbnew.PCB_TRACK):
            s, e = t.GetStart(), t.GetEnd()
            items.append(("seg", t.GetLayerName(), M.mm(s.x), M.mm(s.y),
                          M.mm(e.x), M.mm(e.y), pcbnew.ToMM(t.GetWidth()),
                          net))
        elif isinstance(t, pcbnew.PCB_VIA):
            p = t.GetPosition()
            items.append(("via", F, M.mm(p.x), M.mm(p.y), 0, 0, 0, net))
    for net, spec in PLAN.items():
        for layer, pts in spec["chains"]:
            for i in range(len(pts) - 1):
                x1, y1 = pts[i]
                x2, y2 = pts[i + 1]
                items.append(("seg", layer, x1, y1, x2, y2, W, net))
        for (vx, vy) in spec["vias"]:
            items.append(("via", F, vx, vy, 0, 0, 0, net))
            items.append(("via", B, vx, vy, 0, 0, 0, net))
    return items


def endpoints():
    ep = {}
    for net, spec in PLAN.items():
        pts = set()
        for _, ch in spec["chains"]:
            pts.add((round(ch[0][0], 2), round(ch[0][1], 2)))
            pts.add((round(ch[-1][0], 2), round(ch[-1][1], 2)))
        ep[net] = pts
    return ep


def d_point_rect(px, py, cx, cy, w, h):
    dx = max(abs(px - cx) - w / 2.0, 0.0)
    dy = max(abs(py - cy) - h / 2.0, 0.0)
    return math.hypot(dx, dy)


def d_point_seg(px, py, x1, y1, x2, y2):
    vx, vy = x2 - x1, y2 - y1
    L2 = vx * vx + vy * vy
    if L2 == 0:
        return math.hypot(px - x1, py - y1)
    t = max(0.0, min(1.0, ((px - x1) * vx + (py - y1) * vy) / L2))
    return math.hypot(px - (x1 + t * vx), py - (y1 + t * vy))


def segs_cross(a1, a2, b1, b2):
    def cr(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2 = cr(b1, b2, a1), cr(b1, b2, a2)
    d3, d4 = cr(a1, a2, b1), cr(a1, a2, b2)
    if ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)):
        return True
    def onseg(p, q, r):
        return (min(q[0], r[0]) - 1e-9 <= p[0] <= max(q[0], r[0]) + 1e-9 and
                min(q[1], r[1]) - 1e-9 <= p[1] <= max(q[1], r[1]) + 1e-9)
    return ((d1 == 0 and onseg(a1, b1, b2)) or
            (d2 == 0 and onseg(a2, b1, b2)) or
            (d3 == 0 and onseg(b1, a1, a2)) or
            (d4 == 0 and onseg(b2, a1, a2)))


def seg_seg_dist(a1, a2, b1, b2):
    if segs_cross(a1, a2, b1, b2):
        return 0.0
    return min(
        d_point_seg(a1[0], a1[1], b1[0], b1[1], b2[0], b2[1]),
        d_point_seg(a2[0], a2[1], b1[0], b1[1], b2[0], b2[1]),
        d_point_seg(b1[0], b1[1], a1[0], a1[1], a2[0], a2[1]),
        d_point_seg(b2[0], b2[1], a1[0], a1[1], a2[0], a2[1]))


def seg_rect_dist(a1, a2, cx, cy, w, h):
    """Distance segment-to-rect (0 if any endpoint inside)."""
    if d_point_rect(a1[0], a1[1], cx, cy, w, h) <= 0 or \
            d_point_rect(a2[0], a2[1], cx, cy, w, h) <= 0:
        return 0.0
    pts = [(cx - w / 2, cy - h / 2), (cx + w / 2, cy - h / 2),
           (cx + w / 2, cy + h / 2), (cx - w / 2, cy + h / 2)]
    return min(seg_seg_dist(a1, a2, pts[k], pts[(k + 1) % 4])
               for k in range(4))


def validate(board, nc):
    items = build_items(board)
    ep = endpoints()
    prims = M.edge_primitives(board)
    _, holes = M.extract_outline(board)
    viol = []

    def add(net, layer, what, gap, need, px, py):
        viol.append((net, layer, what, round(gap, 3), round(need, 3),
                     round(px, 2), round(py, 2)))

    for net, spec in PLAN.items():
        via_pts = spec["vias"]
        for layer, pts in spec["chains"]:
            for i in range(len(pts) - 1):
                a1, a2 = pts[i], pts[i + 1]
                x1, y1 = a1
                x2, y2 = a2
                # edge / M2 holes (sampled)
                n = max(2, int(math.hypot(x2 - x1, y2 - y1) / 0.1))
                for j in range(n + 1):
                    px, py = (x1 + (x2 - x1) * j / n,
                              y1 + (y2 - y1) * j / n)
                    d = M.point_edge_dist(px, py, prims) - 0.075 - W / 2.0
                    if d < 0.5 + GUARD:
                        add(net, layer, "EDGE", d, 0.5 + GUARD, px, py)
                    for (hx, hy, hr) in holes or []:
                        dh = math.hypot(px - hx, py - hy) - hr - W / 2.0
                        if dh < 1.5 + GUARD:
                            add(net, layer, f"HOLE({hx},{hy})", dh,
                                1.5 + GUARD, px, py)
                # same-layer items
                for it in items:
                    kind, ly = it[0], it[1]
                    nb = it[7]
                    if nb == net:
                        continue
                    if ly != layer:
                        continue
                    need = max(class_clr(nc, net), class_clr(nc, nb)) + GUARD
                    if kind == "pad":
                        g = seg_rect_dist(a1, a2, it[2], it[3], it[4], it[5])
                        g -= W / 2.0
                    elif kind == "seg":
                        g = seg_seg_dist(a1, a2, (it[2], it[3]),
                                         (it[4], it[5])) - W / 2.0 - it[6] / 2.0
                    else:  # via
                        g = d_point_seg(x1, y1, it[2], it[3], it[2],
                                        it[3])
                        g = seg_seg_dist(a1, a2, (it[2], it[3]), (it[2],
                                        it[3])) - W / 2.0 - VIA_R
                    if g < need:
                        add(net, layer, f"{kind}:{nb}", g, need,
                            (x1 + x2) / 2.0, (y1 + y2) / 2.0)
                # cross-layer PTH holes
                other = B if layer == F else F
                for it in items:
                    if it[0] != "pad" or it[1] != other:
                        continue
                    if it[6] <= 0:
                        continue
                    nb = it[7]
                    if nb == net:
                        continue
                    need = max(class_clr(nc, net), class_clr(nc, nb)) + GUARD
                    g = seg_rect_dist(a1, a2, it[2], it[3], it[6], it[6]) \
                        - W / 2.0
                    if g < need:
                        add(net, layer, f"HOLE@{other}:{nb}", g, need,
                            (x1 + x2) / 2.0, (y1 + y2) / 2.0)
        # vias
        for (vx, vy) in via_pts:
            for it in items:
                kind, ly, nb = it[0], it[1], it[7]
                if nb == net:
                    continue
                if kind == "via":
                    if ly != F:
                        continue
                    need = max(class_clr(nc, net), class_clr(nc, nb)) + \
                        GUARD + 2 * VIA_R
                    g = math.hypot(vx - it[2], vy - it[3])
                elif kind == "pad":
                    if ly == F:
                        need = max(class_clr(nc, net),
                                   class_clr(nc, nb)) + GUARD + VIA_R
                        g = d_point_rect(vx, vy, it[2], it[3], it[4], it[5])
                    else:
                        if it[6] <= 0:
                            continue
                        need = max(class_clr(nc, net),
                                   class_clr(nc, nb)) + GUARD + VIA_R
                        g = d_point_rect(vx, vy, it[2], it[3], it[6], it[6])
                else:  # seg on via's layer(s) — check same layer
                    if ly != F:
                        continue
                    need = max(class_clr(nc, net), class_clr(nc, nb)) + \
                        GUARD + VIA_R
                    g = d_point_seg(vx, vy, it[2], it[3], it[4], it[5]) - \
                        it[6] / 2.0
                if g < need:
                    add(net, "VIA", f"{kind}@{ly}:{nb}", g, need, vx, vy)
            d = M.point_edge_dist(vx, vy, prims) - 0.075 - VIA_R
            if d < 0.5 + GUARD:
                add(net, "VIA", "EDGE", d, 0.5 + GUARD, vx, vy)
            for (hx, hy, hr) in holes or []:
                dh = math.hypot(vx - hx, vy - hy) - hr - VIA_R
                if dh < 1.5 + GUARD:
                    add(net, "VIA", f"HOLE({hx},{hy})", dh, 1.5 + GUARD,
                        vx, vy)
    return viol


def load_plan_file(path):
    """Replace module PLAN with pocket2l.py's solver output JSON."""
    global PLAN
    import json
    raw = json.load(open(path))
    plan = {}
    for net, spec in raw.items():
        chains = [(ly, [(round(x, 2), round(y, 2)) for x, y in pts])
                  for ly, pts in spec["chains"]]
        vias = [(round(x, 2), round(y, 2)) for x, y in spec["vias"]]
        plan[net] = {"chains": chains, "vias": vias}
    PLAN = plan
    return plan


def strap_stats():
    """B.Cu length and strap-link count for the PLAN §3 deviation record."""
    b_len = 0.0
    for spec in PLAN.values():
        for ly, pts in spec["chains"]:
            if ly == "B.Cu":
                b_len += sum(math.dist(pts[k], pts[k + 1])
                             for k in range(len(pts) - 1))
    nvia = sum(len(s["vias"]) for s in PLAN.values())
    return round(b_len, 2), nvia, nvia // 2


def main():
    import os
    import shutil
    ap = argparse.ArgumentParser()
    ap.add_argument("--apply", action="store_true")
    ap.add_argument("--purge", action="store_true",
                    help="stage 1: remove old MOT copper and save, exit")
    ap.add_argument("--plan-file", default=None,
                    help="load PLAN from pocket2l solver JSON instead of "
                         "the built-in hand plan")
    ap.add_argument("--board", default=BOARD)
    args = ap.parse_args()

    if args.plan_file:
        load_plan_file(args.plan_file)
        bl, nv, nl = strap_stats()
        print(f"plan-file {args.plan_file}: B.Cu total {bl:.2f} mm, "
              f"{nl} strap links ({nv} vias)")

    if args.purge:
        board = pcbnew.LoadBoard(args.board)
        n = 0
        for t in list(board.GetTracks()):
            if t.GetNetname() in MOT_NETS:
                board.Remove(t)
                n += 1
        pcbnew.SaveBoard(args.board, board)
        print(f"purged {n} old MOT tracks/vias; saved")
        return

    board = pcbnew.LoadBoard(args.board)
    nc = M.netclass_table(board)
    viol = validate(board, nc)
    if viol:
        print(f"BLOCKED: {len(viol)} violations")
        seen = {}
        for v in viol:
            key = (v[0], v[1], v[2])
            if key not in seen or v[3] < seen[key][3]:
                seen[key] = v
        for v in sorted(seen.values(), key=lambda t: t[3])[:45]:
            print(f"  {v[0]:<8} {v[1]:<8} {v[2]:<26} gap={v[3]:+.3f} "
                  f"need={v[4]:.3f} @({v[5]},{v[6]})")
        sys.exit(1)

    nvia = sum(len(s["vias"]) for s in PLAN.values())
    print(f"validate: PASS (guard {GUARD}); {nvia} vias = {nvia // 2} "
          f"strap links")
    if not args.apply:
        print("dry run; board untouched")
        return

    total_t = total_v = 0
    for net in MOT_NETS:
        spec = PLAN[net]
        for layer, pts in spec["chains"]:
            lay = pcbnew.F_Cu if layer == "F.Cu" else pcbnew.B_Cu
            M.add_track(board, net, W, pts, layer=lay)
            total_t += len(pts) - 1
        for (vx, vy) in spec["vias"]:
            M.add_via(board, net, vx, vy)
            total_v += 1
    pcbnew.SaveBoard(args.board, board)
    print(f"installed: {total_t} track segments, {total_v} vias -> "
          f"{args.board}")


if __name__ == "__main__":
    main()
