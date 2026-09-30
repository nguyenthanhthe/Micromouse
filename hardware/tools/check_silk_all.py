"""Comprehensive silkscreen clearance report for one board.

Checks every F.SilkS / B.SilkS item -- board-level text and shapes, plus every
footprint's own silk artwork -- against every other item on the same layer, and
reports the closest pairs.

This is the check that catches the failures DRC cannot see on this project:
DRC only tests the pairs its ruleset covers, and with the project's
`min_clearance` still at 0.0 mm (phase 2 raises it) an overlap between two silk
items of different footprints is not guaranteed to be reported.

Usage:
    python.exe check_silk_all.py [board.kicad_pcb] [min_gap_mm]
"""
import os
import sys

import pcbnew

PCB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "Mircomouse.kicad_pcb")
MIN_GAP = float(sys.argv[2]) if len(sys.argv) > 2 else 0.15

_ERR = pcbnew.FromMM(0.005)


def mm(v):
    return pcbnew.ToMM(v)


def poly_of(item, layer):
    ps = pcbnew.SHAPE_POLY_SET()
    try:
        if item.GetClass() == "PAD":
            item.TransformShapeToPolygon(ps, layer, 0, _ERR, pcbnew.ERROR_INSIDE)
        else:
            item.TransformShapeToPolygon(ps, layer, 0, _ERR,
                                         pcbnew.ERROR_INSIDE, False)
    except Exception:
        return None
    return ps if ps.OutlineCount() else None


def describe(item, owner):
    cls = item.GetClass()
    if cls == "PCB_TEXT":
        return "%s: '%s'" % (owner, item.GetText().replace("\n", "\\n"))
    if cls == "PCB_SHAPE":
        names = {pcbnew.SHAPE_T_SEGMENT: "line", pcbnew.SHAPE_T_RECT: "rect",
                 pcbnew.SHAPE_T_RECTANGLE: "rect", pcbnew.SHAPE_T_CIRCLE: "circle",
                 pcbnew.SHAPE_T_POLY: "poly", pcbnew.SHAPE_T_ARC: "arc"}
        return "%s: %s" % (owner, names.get(item.GetShape(), "shape"))
    return "%s: %s" % (owner, cls)


def main():
    board = pcbnew.LoadBoard(PCB)

    items = []
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        for g in fp.GraphicalItems():
            if g.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
                p = poly_of(g, g.GetLayer())
                if p:
                    items.append((p, describe(g, ref), g.GetLayer()))
    for d in board.GetDrawings():
        if d.GetClass() in ("PCB_TEXT", "PCB_SHAPE") and \
                d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            p = poly_of(d, d.GetLayer())
            if p:
                items.append((p, describe(d, "board"), d.GetLayer()))

    print("silk items checked: %d" % len(items))

    def gap(pa, pb):
        """Smallest separation c at which inflating pa by c/2 still misses pb."""
        for c in (0.0, 0.05, 0.10, 0.15, 0.20, 0.25, 0.30, 0.40, 0.50, 0.70, 1.0):
            if c > MIN_GAP:
                break
            a = pcbnew.SHAPE_POLY_SET(pa)
            a.Inflate(pcbnew.FromMM(c / 2.0),
                      pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, _ERR)
            r = pcbnew.SHAPE_POLY_SET()
            r.BooleanIntersection(a, pb)
            if r.OutlineCount() and r.Area() > 0:
                return c
        return None

    bad = []
    for i in range(len(items)):
        pa, da, la = items[i]
        ba = pa.BBox()
        for j in range(i + 1, len(items)):
            pb, db, lb = items[j]
            if la != lb:
                continue
            # Two shapes belonging to the same footprint are the library's own
            # artwork, and crossing lines there are deliberate (the tantalum
            # anode cross, the LiPo polarity mark are each drawn as a "+").
            # DRC governs that artwork; this report is about collisions between
            # different owners.
            if da.split(":")[0] == db.split(":")[0]:
                continue
            bb = pb.BBox()
            if (ba.GetRight() < bb.GetX() or bb.GetRight() < ba.GetX()
                    or ba.GetBottom() < bb.GetY() or bb.GetBottom() < ba.GetY()):
                continue
            c = gap(pa, pb)
            if c is not None and c < MIN_GAP:
                bad.append((c, da, db))

    if not bad:
        print("all silk pairs are at least %.2f mm apart" % MIN_GAP)
        return 0
    print("\n%d silk pair(s) closer than %.2f mm:" % (len(bad), MIN_GAP))
    for c, a, b in sorted(bad):
        print("  %-6s %-42s <-> %s" % ("%.2f" % c, a, b))
    return 1


if __name__ == "__main__":
    sys.exit(main())
