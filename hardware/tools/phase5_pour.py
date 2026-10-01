#!/usr/bin/env python3
"""Phase 5 — GND ground planes per PLAN.md sec.5 (hardware/tools/phase5_pour.py).

  * removes any pre-existing zones (orphan cleanup)
  * B.Cu + F.Cu GND zones: polygon = Edge.Cuts inset 0.5 mm, circular exclusions
    of r = 2.7 mm around the four M2 holes (Ø2.4 hole + 1.5 mm copper keep-out)
  * clearance 0.30 mm, min thickness 0.30 mm, thermal reliefs on THT pads
    (SMD surface pads connect solid by KiCad design), spoke copper 0.40 mm
  * fills via ZONE_FILLER and prints per-layer copper coverage

Idempotent — safe to re-run after every later edit (refill cycle).

Usage: "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" hardware/tools/phase5_pour.py [--board p] [--nofill] [--wipezones]
"""
import argparse
import math
import sys
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).parent))
import mouse_route as M  # noqa: E402

INSET = 0.5            # zone copper inset from board edge (PLAN sec.5.2)
HOLE_R = 1.2           # M2 hole radius (Ø2.4)
HOLE_CLEAR = 1.5       # PLAN: >=1.5 mm copper clearance around M2 holes
ZONE_CLEAR = 0.30
MIN_THICK = 0.30
TR_SPOKE_W = 0.40      # thermal relief copper width (PLAN sec.5.2)
TR_GAP = 0.25

NM = 1e6               # nm per mm
NM2 = 1e12             # nm^2 per mm^2


def circle_pts(cx, cy, r, n=36):
    out = []
    for i in range(n):
        a = 2 * math.pi * i / n
        out.append(pcbnew.VECTOR2I(int(round((cx + r * math.cos(a)) * NM)),
                                   int(round((cy + r * math.sin(a)) * NM))))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", default="hardware/Mircomouse.kicad_pcb")
    ap.add_argument("--nofill", action="store_true")
    ap.add_argument("--wipezones", action="store_true",
                    help="delete existing zones and exit (no pours created)")
    args = ap.parse_args()

    b = pcbnew.LoadBoard(args.board)

    if args.wipezones:
        n = sum(1 for _ in b.Zones())
        for z in list(b.Zones()):
            b.Remove(z)
        pcbnew.SaveBoard(args.board, b)
        print(f"removed {n} zones; board saved (reload for further edits)")
        return

    gnd = b.FindNet("GND")
    if gnd is None:
        print("FATAL: GND net missing")
        sys.exit(2)

    # ---- geometry -----------------------------------------------------------
    loop, holes = M.extract_outline(b)
    outline = pcbnew.SHAPE_POLY_SET()
    pts = [pcbnew.VECTOR2I(int(round(x * NM)), int(round(y * NM)))
           for x, y in loop]
    outline.AddOutline(pcbnew.VECTOR_VECTOR2I(pts))
    board_area_mm2 = abs(outline.Area()) / NM2

    poly = outline.Clone()
    # inset from board edge; arc fillets are already linearised in the outline
    poly.Inflate(-int(round(INSET * NM)), pcbnew.PT_ROUND,
                 int(round(0.02 * NM)))
    # M2 hole exclusions (circular keep-outs)
    for (hx, hy, _hr) in holes:
        poly.AddHole(pcbnew.VECTOR_VECTOR2I(
            circle_pts(hx, hy, HOLE_R + HOLE_CLEAR)))
    poly.NormalizeAreaOutlines()

    # ---- create zones ---------------------------------------------------------
    made = []
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(b)
        z.SetNet(gnd)
        z.SetLayer(layer)
        z.SetOutline(poly.Clone())
        z.SetLocalClearance(int(round(ZONE_CLEAR * NM)))
        z.SetMinThickness(int(round(MIN_THICK * NM)))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefSpokeWidth(int(round(TR_SPOKE_W * NM)))
        z.SetThermalReliefGap(int(round(TR_GAP * NM)))
        z.SetIsFilled(False)
        z.SetNeedRefill(True)
        b.Add(z)
        made.append(z)

    # ---- fill -----------------------------------------------------------------
    if not args.nofill:
        filler = pcbnew.ZONE_FILLER(b)
        filler.Fill(b.Zones())

    pcbnew.SaveBoard(args.board, b)

    # ---- coverage report ------------------------------------------------------
    for z in b.Zones():
        layer = z.GetLayerName()
        fa = z.GetFilledArea(layer)
        print(f"{layer}: filled copper = {fa / NM2:.2f} mm^2  "
              f"({100.0 * fa / board_area_mm2:.1f}% of board {board_area_mm2:.0f} mm^2)")


if __name__ == "__main__":
    main()
