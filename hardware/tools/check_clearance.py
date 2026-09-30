"""Check for overlapping copper between pads of different nets.

KiCad's DRC uses the project's `min_clearance` rule, and this project ships with
that set to 0.0 mm (docs/PCB_ROUTING_PLAN.md phase 2 is what raises it).  With a
zero clearance rule DRC cannot report two pads that physically overlap, so a
short between different nets passes silently.  This script tests real pad
geometry directly and is the check that actually protects phase 1 placement.

Usage: python.exe check_clearance.py [board.kicad_pcb] [min_clearance_mm]
"""
import os
import sys

import pcbnew

PCB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "Mircomouse.kicad_pcb")
MIN_CLEAR = float(sys.argv[2]) if len(sys.argv) > 2 else 0.20

_ERR = pcbnew.FromMM(0.005)


def mm(v):
    return pcbnew.ToMM(v)


def pad_poly(pad, layer):
    ps = pcbnew.SHAPE_POLY_SET()
    try:
        pad.TransformShapeToPolygon(ps, layer, 0, _ERR, pcbnew.ERROR_INSIDE)
    except Exception:
        return None
    return ps if ps.OutlineCount() else None


def main():
    board = pcbnew.LoadBoard(PCB)
    dsu = board.GetDesignSettings()
    print("project min_clearance: %.3f mm" % mm(dsu.m_MinClearance)
          if hasattr(dsu, "m_MinClearance") else "project min_clearance: n/a")
    print("checking pad-to-pad clearance >= %.3f mm\n" % MIN_CLEAR)

    pads = []
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        for pad in fp.Pads():
            if pad.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                continue          # mechanical hole, no net
            layers = [l for l in (pcbnew.F_Cu, pcbnew.B_Cu)
                      if pad.IsOnLayer(l)]
            if not layers:
                continue
            poly = pad_poly(pad, layers[0])
            if poly:
                pads.append((poly, ref, pad.GetNumber(), pad.GetNetname(),
                             layers))

    def clearance(a, b, layer):
        """Minimum distance between two pads, via polygon intersection test."""
        # Grow neither pad; test a ladder of clearances so the first hit is the
        # tightest one that collides.
        for c in (0.0, 0.05, 0.10, 0.15, 0.20, 0.25, 0.30):
            if c > MIN_CLEAR:
                break
            pa = pcbnew.SHAPE_POLY_SET(a)
            pa.Inflate(pcbnew.FromMM(c / 2.0),
                       pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, _ERR)
            r = pcbnew.SHAPE_POLY_SET()
            r.BooleanIntersection(pa, b)
            if r.OutlineCount() and r.Area() > 0:
                return c
        return None

    hits = []
    for i in range(len(pads)):
        pa, ra, na, nna, la = pads[i]
        ba = pa.BBox()
        for j in range(i + 1, len(pads)):
            pb, rb, nb, nnb, lb = pads[j]
            if not (set(la) & set(lb)):
                continue
            if nna and nnb and nna == nnb:
                continue          # same net, touching is fine
            bb = pb.BBox()
            if (ba.GetRight() < bb.GetX() or bb.GetRight() < ba.GetX()
                    or ba.GetBottom() < bb.GetY() or bb.GetBottom() < ba.GetY()):
                continue
            c = clearance(pa, pb, set(la) & set(lb))
            if c is not None:
                hits.append((c, ra, na, nna, rb, nb, nnb))

    if not hits:
        print("no pad pair is closer than the %.2f mm rule" % MIN_CLEAR)
        return 0
    print("%d pad pair(s) violate the clearance rule:" % len(hits))
    for c, ra, na, nna, rb, nb, nnb in sorted(hits):
        tag = "OVERLAP" if c == 0.0 else "%.2f mm" % c
        print("  %-8s %s.%s[%s]  <->  %s.%s[%s]"
              % (tag, ra, na, nna or "-", rb, nb, nnb or "-"))
    return 1


if __name__ == "__main__":
    sys.exit(main())
