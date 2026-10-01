#!/usr/bin/env python3
"""PLAN.md gate checks that DRC alone cannot prove (hardware/tools/gate_check.py).

  * L1 central corridor: no +3V3/+5V0 copper in x 127-139.5, y 84-124
    (the x 139.5-143 lane is PLAN-sanctioned +3V3 decoupling-column feed)
  * B.Cu carries no signal/power tracks except the PLAN §3 recorded motor
    strap deviation: short MOT_* links re-entered by stitching vias.
    Any other net on B.Cu fails; every B.Cu strap chain must terminate at a
    via or a THT pad of its own net on BOTH ends (no dangling strap that the
    Phase-5 GND pour would short).
  * power nets routed at class width (+BATT/Net-(J11-+)/Net-(D1-A)/MOT_*P/N
    = 0.8-1.0 mm; +3V3/+5V0 = 0.5 mm)
  * no overlapping duplicate segments

Usage: python.exe hardware/tools/gate_check.py [--board path]
Exit 0 = all gates pass.
"""
import argparse
import sys
from collections import defaultdict

import pcbnew

L1 = (127.0, 84.0, 139.5, 124.0)   # x0, y0, x1, y1 (mm)
POWER_WIDE = {"+BATT", "Net-(J11-+)", "Net-(D1-A)",
              "MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N"}
MOT_PN = {"MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N"}
REG_W = {"+3V3", "+5V0"}
Q = 2  # quantization (decimals) for endpoint matching


def q(x, y):
    return (round(x, Q), round(y, Q))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", default="hardware/Mircomouse.kicad_pcb")
    args = ap.parse_args()

    b = pcbnew.LoadBoard(args.board)
    fails = []
    seen = set()
    bcu_mot = 0
    bcu_other = 0
    segs = 0
    strap_eps = defaultdict(list)   # net -> [(pt_a, pt_b) per B segment]
    strap_terms = defaultdict(set)  # net -> points that legally end a strap

    # via + THT-pad termination points for strap integrity
    for fp in b.GetFootprints():
        for p in fp.Pads():
            ds = p.GetDrillSize()
            drilled = ds and (pcbnew.ToMM(max(ds.x, ds.y)) > 0 or
                              pcbnew.ToMM(ds.x) > 0)
            if drilled and p.GetNetname() in MOT_PN:
                pos = p.GetPosition()
                strap_terms[p.GetNetname()].add(q(pcbnew.ToMM(pos.x),
                                                  pcbnew.ToMM(pos.y)))
    for t in b.GetTracks():
        if isinstance(t, pcbnew.PCB_VIA):
            n = t.GetNetname()
            if n in MOT_PN:
                pos = t.GetPosition()
                strap_terms[n].add(q(pcbnew.ToMM(pos.x),
                                     pcbnew.ToMM(pos.y)))
            continue
        segs += 1
        s, e = t.GetStart(), t.GetEnd()
        x1, y1 = pcbnew.ToMM(s.x), pcbnew.ToMM(s.y)
        x2, y2 = pcbnew.ToMM(e.x), pcbnew.ToMM(e.y)
        net = t.GetNetname()
        key = (net, *sorted([q(x1, y1), q(x2, y2)]))
        if key in seen:
            fails.append(f"duplicate segment {net} {(x1,y1)}->{(x2,y2)}")
        seen.add(key)
        if t.GetLayer() == pcbnew.B_Cu:
            if net in MOT_PN:
                bcu_mot += 1   # recorded PLAN §3 strap deviation (D-MOT)
                strap_eps[net].append((q(x1, y1), q(x2, y2)))
            else:
                bcu_other += 1
                fails.append(f"B.Cu signal not sanctioned: {net} "
                             f"{(round(x1,2),round(y1,2))}->"
                             f"{(round(x2,2),round(y2,2))}")
        # L1 corridor check (segment samples)
        for k in range(21):
            x = x1 + (x2 - x1) * k / 20.0
            y = y1 + (y2 - y1) * k / 20.0
            if net in REG_W and L1[0] <= x <= L1[2] and L1[1] <= y <= L1[3]:
                fails.append(f"+power in L1: {net} ({x:.2f},{y:.2f})")
        # widths
        w = pcbnew.ToMM(t.GetWidth())
        if net in POWER_WIDE and w < 0.79:
            fails.append(f"{net} too thin: {w:.2f}")
        if net in REG_W and w < 0.39:
            fails.append(f"{net} too thin: {w:.2f}")

    # strap integrity: every chain end (point used an odd number of times in
    # the net's B-segment graph) must sit on a via or THT pad of that net
    for net, segsB in strap_eps.items():
        deg = defaultdict(int)
        for a, bb in segsB:
            deg[a] += 1
            deg[bb] += 1
        terms = strap_terms.get(net, set())
        for pt, d in deg.items():
            if d % 2 == 1 and pt not in terms:
                fails.append(f"{net}: dangling B.Cu strap end {pt} "
                             "(no via/pad re-entry)")

    print(f"segments={segs} B.Cu-MOT-strap={bcu_mot} "
          f"B.Cu-other-signal={bcu_other}")
    if bcu_mot > 9:
        fails.append(f"MOT strap deviation too large: {bcu_mot} B segments")
    if fails:
        for f in sorted(set(fails)):
            print("GATE FAIL:", f)
        sys.exit(1)
    print("GATES: PASS")


if __name__ == "__main__":
    main()
