#!/usr/bin/env python3
"""Mircomouse routing driver (PLAN.md phases 1-4).

Hybrid design:
  * this script  = the routing engine (pcbnew/SWIG, headless, deterministic)
  * Konnect MCP  = DRC gate, netclass inspection, zone creation, exports

Routing model
  F.Cu : every signal and power connection (PLAN.md sec.3)
  B.Cu : untouched here - Phase 5 pours the GND plane
  GND  : skipped (resolved by the zone pour)

Sequential 8-direction A* over a clearance-correct raster. Tracks are committed
net-by-net so each finished route becomes an obstacle for the next, which makes
crossings impossible by construction.

Usage:
  python.exe tools/route_board.py --list
  python.exe tools/route_board.py --phase 1
  python.exe tools/route_board.py --nets +BATT,MOT_L_P
  python.exe tools/route_board.py --all
"""
import argparse
import json
import math
import sys
import time
from pathlib import Path

import numpy as np
import pcbnew

sys.path.insert(0, str(Path(__file__).parent))
import mouse_route as M  # noqa: E402

BOARD = "hardware/Mircomouse.kicad_pcb"

# U1 2x20 socket interior: no copper (PLAN.md sec.3)
U1_SOCKET_KEEPOUT = (147.27, 73.81, 160.81, 123.77)

# ---------------------------------------------------------------- phase tables
# PLAN.md sec.4 - routing order matters: power first, then critical, then slow.
PHASE1 = ["Net-(J11-+)", "Net-(D1-A)", "+BATT"]
PHASE2 = ["MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N", "+5V0", "+3V3"]
PHASE3 = ["MOT_IN1", "MOT_IN2", "MOT_IN3", "MOT_IN4", "MOT_EEP", "Net-(J2-EEP)",
          "MOT_FAULT", "VBAT_SENSE", "I2C1_SCL", "I2C1_SDA", "MPU_INT"]
PHASE4 = ["XSHUT_1", "XSHUT_2", "XSHUT_3", "XSHUT_4",
          "ENC_L_A", "ENC_L_B", "ENC_R_A", "ENC_R_B",
          "LED_STATUS_1", "LED_STATUS_2", "LED_STATUS_3",
          "Net-(LED1-K)", "Net-(LED2-A)", "Net-(LED3-A)", "Net-(LED4-A)",
          "Net-(LED5-A)", "Net-(LED6-A)",
          "BTN_MODE", "BTN_START",
          "DIP_SW1", "DIP_SW2", "DIP_SW3",
          "UART1_TX", "UART1_RX", "JUMP_PC14", "JUMP_PC15"]

PHASES = {1: PHASE1, 2: PHASE2, 3: PHASE3, 4: PHASE4}

# PLAN.md sec.4 Phase 2 gate: "no +3V3/+5V0 track enters L1 (central corridor
# x 127-143, y 84-124 — reserved for motor PWM/encoder verticals)".
# The corridor is truncated at x=139.5: PLAN sec.4.2 explicitly sanctions
# +3V3 feeds to the x≈141.6 decoupling column (C1/C2/C8/R8/R9 pad-1) hugging
# the corridor's east wall; only the motor/signal verticals live inboard.
L1_CENTRAL_CORRIDOR = (127.0, 84.0, 139.5, 124.0)
L1_FORBIDDEN_NETS = {"+3V3", "+5V0"}


# --------------------------------------------------------------------------- #
def pad_index(board):
    idx = {}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            idx[(fp.GetReference(), p.GetNumber())] = p
    return idx


def net_pads(board):
    """netname -> [(ref, padnum, x, y), ...]"""
    out = {}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            n = p.GetNetname()
            if not n:
                continue
            pos = p.GetPosition()
            out.setdefault(n, []).append(
                (fp.GetReference(), p.GetNumber(), M.mm(pos.x), M.mm(pos.y)))
    return out


def mst_edges(pads):
    """Prim MST over pad positions -> list of (i, j)."""
    n = len(pads)
    if n < 2:
        return []
    inn = {0}
    edges = []
    while len(inn) < n:
        best = None
        for i in inn:
            for j in range(n):
                if j in inn:
                    continue
                d = math.dist(pads[i][2:], pads[j][2:])
                if best is None or d < best[0]:
                    best = (d, i, j)
        edges.append((best[1], best[2]))
        inn.add(best[2])
    return edges


# --------------------------------------------------------------------------- #
def route_connection(board, raster, netname, width, clearance, netcls,
                     src_pad, dst_pad, keepouts, turn_penalty=0.30, avoid=(),
                     prims=(), holes=()):
    """Route src_pad -> dst_pad with edge-margin retry.

    Returns (points, edge_violations). The raster's own margins guide A*, but
    snap45/chamfer post-processing can drift a polyline toward Edge.Cuts or an
    M2 hole; the final geometry is validated against the exact distance fields
    and retried with a wider edge/hole keepout when needed.
    """
    sp = src_pad.GetPosition()
    dp = dst_pad.GetPosition()
    endpoints = [(M.mm(sp.x), M.mm(sp.y)), (M.mm(dp.x), M.mm(dp.y))]

    def attempt(edge_extra):
        free = raster.free_mask(netname, width, clearance, netcls,
                                extra_keepouts=list(keepouts) + list(avoid),
                                edge_extra=edge_extra)
        if not free.any():
            return None

        def cell_of(pad):
            pos = pad.GetPosition()
            return (int((M.mm(pos.x) - raster.ox) / M.GRID),
                    int((M.mm(pos.y) - raster.oy) / M.GRID))

        s = M.nearest_free(free, cell_of(src_pad), radius=40)
        d = M.nearest_free(free, cell_of(dst_pad), radius=40)
        if s is None or d is None:
            return None

        # goal distance field for a stronger heuristic
        goals = [d]
        gf = np.full(free.shape, 0.0, dtype=np.float32)
        if free[d[1], d[0]]:
            gm = np.zeros(free.shape, dtype=bool)
            gm[d[1], d[0]] = True
            gf = M.edt(gm, 400) * 1.0
        path = M.astar(free, [s], goals, turn_penalty=turn_penalty, goal_field=gf)
        if path is None:
            return None

        pts = M.cells_to_points(path, raster.ox, raster.oy)
        pts = M.simplify(pts)
        pts = M.snap45(pts)
        pts = M.chamfer_corners(pts)

        # force exact pad endpoints
        pts[0] = endpoints[0]
        pts[-1] = endpoints[1]
        # drop duplicate consecutive points
        clean = [pts[0]]
        for p in pts[1:]:
            if math.dist(p, clean[-1]) > 1e-4:
                clean.append(p)
        return clean

    best, best_bad = None, None
    for edge_extra in (0.0, 0.4, 0.7):
        pts = attempt(edge_extra)
        if pts is None:
            continue
        bad = M.polyline_edge_violations_exact(prims, pts, width,
                                               endpoints=endpoints)
        bad += M.polyline_hole_violations_exact(holes, pts, width,
                                                endpoints=endpoints)
        if not bad:
            return pts, 0
        if best is None or len(bad) < len(best_bad):
            best, best_bad = pts, bad
    return best, (len(best_bad) if best_bad is not None else 0)


def build_raster(board, keepouts):
    loop, holes = M.extract_outline(board)
    return M.Raster(board, loop, holes, keepouts=keepouts)


def route_net(board, raster, netname, netcls, keepouts, turn_penalty=0.30,
              prims=(), holes=()):
    """Route all pads of one net via MST. Returns (ok_count, fail_list, points)."""
    pads_by_net = net_pads(board)
    pads = pads_by_net.get(netname, [])
    if len(pads) < 2:
        return 0, [], []
    cls, width, clearance = netcls.get(netname, ("Default", 0.25, 0.25))
    net_keepouts = list(keepouts)
    if netname in L1_FORBIDDEN_NETS:
        net_keepouts.append(L1_CENTRAL_CORRIDOR)

    idx = pad_index(board)
    edges = mst_edges(pads)
    ok, fail = 0, []
    segs = []
    for i, j in edges:
        a = idx.get((pads[i][0], pads[i][1]))
        b = idx.get((pads[j][0], pads[j][1]))
        if a is None or b is None:
            fail.append((pads[i][:2], pads[j][:2], "pad lookup"))
            continue
        pts, edge_viol = route_connection(board, raster, netname, width,
                                          clearance, netcls, a, b, net_keepouts,
                                          turn_penalty=turn_penalty,
                                          prims=prims, holes=holes)
        if pts is None:
            fail.append((pads[i][:2], pads[j][:2], "no path"))
            continue
        if edge_viol:
            fail.append((pads[i][:2], pads[j][:2],
                         f"edge-drift x{edge_viol}"))
        M.add_track(board, netname, width, pts)
        segs.append(pts)
        ok += 1
    return ok, fail, segs


# --------------------------------------------------------------------------- #
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", default=BOARD)
    ap.add_argument("--phase", type=int, action="append")
    ap.add_argument("--nets")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--wipe", action="store_true",
                    help="delete ALL tracks and vias before routing")
    ap.add_argument("--out", default=None, help="save board here")
    ap.add_argument("--report", default="route_report.json")
    args = ap.parse_args()

    if args.list:
        board = pcbnew.LoadBoard(args.board)
        pn = net_pads(board)
        nc = M.netclass_table(board)
        for net in sorted(pn):
            if net == "GND":
                continue
            print(f"  {net:<18} pads={len(pn[net]):2} cls={nc.get(net,('?',))[0]}")
        return

    board = pcbnew.LoadBoard(args.board)
    if args.wipe:
        n = 0
        for t in list(board.GetTracks()):
            board.Remove(t)
            n += 1
        pcbnew.SaveBoard(args.board, board)
        print(f"wiped {n} tracks/vias; board saved clean")
        return
    keepouts = [U1_SOCKET_KEEPOUT]
    t0 = time.time()
    raster = build_raster(board, keepouts)
    netcls = M.netclass_table(board)
    prims = M.edge_primitives(board)
    _, holes = M.extract_outline(board)
    print(f"raster ready {time.time()-t0:.1f}s  {raster.w}x{raster.h}")

    if args.all:
        todo = PHASE1 + PHASE2 + PHASE3 + PHASE4
    elif args.phase:
        todo = []
        for p in args.phase:
            todo += PHASES[p]
    elif args.nets:
        todo = [n.strip() for n in args.nets.split(",") if n.strip()]
    else:
        print("nothing selected; use --list/--phase/--nets/--all")
        return

    report = {}
    for net in todo:
        t = time.time()
        ok, fail, segs = route_net(board, raster, net, netcls, keepouts,
                                   prims=prims, holes=holes)
        nseg = sum(len(s) - 1 for s in segs)
        report[net] = {"ok": ok, "fail": len(fail), "segments": nseg,
                       "failures": [list(map(str, f)) for f in fail]}
        status = "OK " if not fail else "FAIL"
        print(f"  [{status}] {net:<18} {ok} conns, {nseg} segs, "
              f"{time.time()-t:.1f}s"
              + (f"  FAILURES={fail}" if fail else ""))

    out = args.out or args.board
    pcbnew.SaveBoard(out, board)
    Path(args.report).write_text(json.dumps(report, indent=1))
    print(f"\nSaved -> {out}")
    print(f"Report -> {args.report}")
    nfail = sum(v["fail"] for v in report.values())
    print(f"Total failed connections: {nfail}")


if __name__ == "__main__":
    main()
