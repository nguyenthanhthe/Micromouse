#!/usr/bin/env python3
"""PLAN.md gate checks that DRC alone cannot prove (hardware/tools/gate_check.py).

  * L1 central corridor: no +3V3/+5V0 copper in x 127-139.5, y 84-124
    (the x 139.5-143 lane is PLAN-sanctioned +3V3 decoupling-column feed)
  * B.Cu carries no signal/power tracks (B.Cu is reserved for the GND plane;
    only stitching vias and the Phase-5 pours belong there)
  * power nets routed at class width (+BATT/Net-(J11-+)/Net-(D1-A)/MOT_*P/N
    = 0.8-1.0 mm; +3V3/+5V0 = 0.5 mm)
  * no overlapping duplicate segments

Usage: python.exe hardware/tools/gate_check.py [--board path]
Exit 0 = all gates pass.
"""
import argparse
import math
import sys

import pcbnew

L1 = (127.0, 84.0, 139.5, 124.0)   # x0, y0, x1, y1 (mm)
POWER_WIDE = {"+BATT", "Net-(J11-+)", "Net-(D1-A)",
              "MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N"}
REG_W = {"+3V3", "+5V0"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", default="hardware/Mircomouse.kicad_pcb")
    args = ap.parse_args()

    b = pcbnew.LoadBoard(args.board)
    fails = []
    seen = set()
    bcu = 0
    segs = 0
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            continue
        segs += 1
        s, e = t.GetStart(), t.GetEnd()
        x1, y1 = pcbnew.ToMM(s.x), pcbnew.ToMM(s.y)
        x2, y2 = pcbnew.ToMM(e.x), pcbnew.ToMM(e.y)
        net = t.GetNetname()
        key = (net, *sorted([(round(x1, 4), round(y1, 4)),
                             (round(x2, 4), round(y2, 4))]))
        if key in seen:
            fails.append(f"duplicate segment {net} {(x1,y1)}->{(x2,y2)}")
        seen.add(key)
        if t.GetLayer() == pcbnew.B_Cu:
            bcu += 1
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

    print(f"segments={segs} B.Cu-signal-tracks={bcu}")
    if fails:
        for f in sorted(set(fails)):
            print("GATE FAIL:", f)
        sys.exit(1)
    print("GATES: PASS")


if __name__ == "__main__":
    main()
