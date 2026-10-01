#!/usr/bin/env python3
"""Phase 5 — GND stitching & thermal vias per PLAN.md sec.5.4-5.6
(hardware/tools/phase5_vias.py)

  * point-of-load via (0.6/0.3, pad copper <=0.6 mm away) for EVERY SMD GND pad
  * thermal cluster (4-6 vias, 1.2 mm grid) under/around J2:6 and the DRV8833
    module centre, plus 2 vias at the C5/C6 GND sides
  * mesh: GND vias on a ~5 mm grid across the pour area (the zone polygon:
    Edge.Cuts inset 0.5, M2 exclusions r2.7), skipping pads, tracks, other
    vias, the U1 socket interior and the ToF J3-J6 25 deg optical cones
  * board rules honoured: copper/holes >=0.5 from edge, >=1.5 around M2 holes,
    >=0.25 drill edge-to-edge... verified against real DRC afterwards.

Usage: python.exe hardware/tools/phase5_vias.py [--board p] [--apply]
"""
import argparse
import math
import sys
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).parent))
import mouse_route as M  # noqa: E402

VIA_PAD = 0.6
VIA_DRILL = 0.3
HR = VIA_PAD / 2.0          # 0.3
HD = VIA_DRILL / 2.0         # 0.15
EDGE_CLEAR = 0.5
HOLE_CLEAR = 1.5
MIN_GAP = 0.25               # via copper to foreign copper
VIA_VIA = 0.9                # pad-to-pad between stitching vias
POL_TARGET = 0.6             # max distance pad-edge -> via centre
SOCKET = (147.27, 73.81, 160.81, 123.77)   # U1 interior (no routing/vias)
GRID = 5.0
NM = 1e6

TOF = ["J3", "J4", "J5", "J6"]


def d2pt_seg(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((px - x1) * dx + (py - y1) * dy) / l2))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


class World:
    """Static + dynamic obstacles for via placement."""

    def __init__(self, board):
        self.board = board
        loop, holes = M.extract_outline(board)
        self.holes = holes                      # M2 circles (cx,cy,r)
        # edge primitives
        self.seg_edges = []
        for d in board.GetDrawings():
            if d.GetLayer() != pcbnew.Edge_Cuts:
                continue
            st = d.GetShape()
            if st == pcbnew.SHAPE_T_SEGMENT:
                s, e = M._pt(d.GetStart()), M._pt(d.GetEnd())
                self.seg_edges.append((s[0], s[1], e[0], e[1]))
            elif st == pcbnew.SHAPE_T_ARC:
                c = M._pt(d.GetCenter())
                r = M.mm(d.GetRadius())
                a0 = d.GetArcAngleStart().AsDegrees()
                da = d.GetArcAngle().AsDegrees()
                n = max(4, int(abs(da) / 3.0) + 1)
                pts = []
                for i in range(n + 1):
                    a = math.radians(a0 + da * i / n)
                    pts.append((c[0] + r * math.cos(a), c[1] + r * math.sin(a)))
                for i in range(len(pts) - 1):
                    self.seg_edges.append((pts[i][0], pts[i][1],
                                           pts[i + 1][0], pts[i + 1][1]))
        # copper items
        self.tracks = []     # (x1,y1,x2,y2,w,net)
        self.pads = []       # (x,y,bx0,by0,bx1,by1,drill_r,net,smd)
        for t in board.GetTracks():
            if t.Type() == pcbnew.PCB_VIA_T:
                p = t.GetPosition()
                self.pads.append((M.mm(p.x), M.mm(p.y),
                                  M.mm(p.x) - VIA_PAD / 2, M.mm(p.y) - VIA_PAD / 2,
                                  M.mm(p.x) + VIA_PAD / 2, M.mm(p.y) + VIA_PAD / 2,
                                  VIA_DRILL / 2, t.GetNetname(), True))
            else:
                s, e = t.GetStart(), t.GetEnd()
                self.tracks.append((M.mm(s[0]), M.mm(s[1]),
                                    M.mm(e[0]), M.mm(e[1]),
                                    M.mm(t.GetWidth()), t.GetNetname()))
        for fp in board.GetFootprints():
            rot = fp.GetOrientationDegrees()
            for p in fp.Pads():
                pos = p.GetPosition()
                bb = p.GetBoundingBox()
                try:
                    dr = M.mm(p.GetDrillShape().x) / 2.0
                except Exception:
                    dr = 0.0
                if p.GetShape() in (pcbnew.PAD_SHAPE_CIRCLE,
                                    pcbnew.PAD_SHAPE_OVAL) and p.GetDrill() :
                    dr = max(M.mm(p.GetDrill().x) / 2.0, dr)
                self.pads.append((M.mm(pos.x), M.mm(pos.y),
                                  M.mm(bb.GetX()), M.mm(bb.GetY()),
                                  M.mm(bb.GetRight()), M.mm(bb.GetBottom()),
                                  dr, p.GetNetname(),
                                  p.GetLayer() == pcbnew.F_Cu and p.IsSmd()))
        # ToF optical cones (apex, axis, half-angle, length)
        cx0, cy0 = 146.1, 99.2   # board centre
        self.cones = []
        for fp in board.GetFootprints():
            if fp.GetReference() not in TOF:
                continue
            fx, fy = M.mm(fp.GetPosition().x), M.mm(fp.GetPosition().y)
            ax = fx - cx0
            ay = fy - cy0
            L = math.hypot(ax, ay) or 1.0
            self.cones.append((fx, fy, ax / L, ay / L,
                               math.radians(12.5), 14.0))

    # ------------------------------------------------------------------
    def in_cone(self, x, y):
        for (fx, fy, ax, ay, ha, ln) in self.cones:
            dx, dy = x - fx, y - fy
            if math.hypot(dx, dy) > ln:
                continue
            L = math.hypot(dx, dy)
            if L < 1e-6:
                return True
            c = (dx * ax + dy * ay) / L
            if c > 0 and math.acos(min(1.0, c)) < ha:
                return True
        return False

    def in_socket(self, x, y):
        return SOCKET[0] < x < SOCKET[2] and SOCKET[1] < y < SOCKET[3]

    def blocked(self, x, y, net="GND"):
        # board edge: pad edge -> >= EDGE_CLEAR
        for (x1, y1, x2, y2) in self.seg_edges:
            if d2pt_seg(x, y, x1, y1, x2, y2) < EDGE_CLEAR + HR + 0.05:
                return "edge"
        # M2 holes: drill edge -> >= HOLE_CLEAR from hole edge
        for (hx, hy, hr) in self.holes:
            if math.hypot(x - hx, y - hy) < hr + HD + HOLE_CLEAR:
                return "M2"
        # ToF cones: no routed/via copper
        if self.in_cone(x, y):
            return "ToF-cone"
        if self.in_socket(x, y):
            return "socket"
        # other-via spacing
        for t in self.board.GetTracks():
            if t.Type() != pcbnew.PCB_VIA_T:
                continue
            p = t.GetPosition()
            if math.hypot(x - M.mm(p.x), y - M.mm(p.y)) < VIA_VIA:
                return "via-via"
        # foreign copper: tracks and pads of other nets
        for (x1, y1, x2, y2, w, tn) in self.tracks:
            if tn == net:
                continue
            need = HR + MIN_GAP + w / 2.0 + 0.02
            if d2pt_seg(x, y, x1, y1, x2, y2) < need:
                return f"track[{tn}]"
        # pads: any pad with drill hole -> drill-to-drill / annular rule
        for (px, py, bx0, by0, bx1, by1, dr, pn, smd) in self.pads:
            if dr > 0:
                if math.hypot(x - px, y - py) < dr + HD + 0.2:
                    return f"drill[{pn}]"
            if pn == net and smd:
                continue          # GND SMD pads may be touched by POL vias
            if pn == net and not smd:
                continue
            need = HR + MIN_GAP + 0.02
            if pn == net:
                need = 0.0        # same net: electrical rule doesn't apply,
            # but keep foreign copper geometric check for other nets:
            if pn != net:
                qx = max(bx0, min(x, bx1))
                qy = max(by0, min(y, by1))
                if math.hypot(x - qx, y - qy) < need:
                    return f"pad[{pn}]"
        return None

    # ------------------------------------------------------------------
    def place(self, x, y, net="GND"):
        r = self.blocked(x, y, net)
        if r:
            return r
        M.add_via(self.board, net, x, y, dia=VIA_PAD, drill=VIA_DRILL)
        self.pads.append((x, y, x - HR, y - HR, x + HR, y + HR, HD, net, True))
        return None


def gnd_smd_pads(board):
    out = []
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetNetname() == "GND" and p.IsSmd():
                pos = p.GetPosition()
                bb = p.GetBoundingBox()
                out.append((fp.GetReference(), p.GetNumber(),
                            M.mm(pos.x), M.mm(pos.y),
                            M.mm(bb.GetX()), M.mm(bb.GetY()),
                            M.mm(bb.GetRight()), M.mm(bb.GetBottom())))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", default="hardware/Mircomouse.kicad_pcb")
    ap.add_argument("--apply", action="store_true")
    args = ap.parse_args()

    b = pcbnew.LoadBoard(args.board)
    w = World(b)
    placed = []
    missed = []

    def try_ring(x, y, tag, want=1):
        got = 0
        # candidate ring: axis directions then diagonals
        for d in (0.45, 0.60, 0.75):
            for (ox, oy) in ((d, 0), (-d, 0), (0, d), (0, -d),
                             (d * 0.707, d * 0.707), (d * 0.707, -d * 0.707),
                             (-d * 0.707, d * 0.707), (-d * 0.707, -d * 0.707)):
                if got >= want:
                    break
                if args.apply:
                    r = w.place(x + ox, y + oy)
                else:
                    r = w.blocked(x + ox, y + oy)
                if r is None:
                    placed.append((tag, round(x + ox, 2), round(y + oy, 2)))
                    got += 1
                    break
            if got >= want:
                break
        return got

    # ---- 5.4 point-of-load: every SMD GND pad, via <=0.6 mm from pad edge --
    npol = 0
    for (ref, num, px, py, x0, y0, x1, y1) in gnd_smd_pads(b):
        # ring centred on pad, candidate distance = pad half-extent + offset
        hx, hy = (x1 - x0) / 2.0, (y1 - y0) / 2.0
        base = max(hx, hy)
        got = 0
        for off in (0.30, 0.45, 0.60):
            d = base + off
            for (ox, oy) in ((d, 0), (-d, 0), (0, d), (0, -d)):
                cx, cy = px + ox, py + oy
                if args.apply:
                    r = w.place(cx, cy)
                else:
                    r = w.blocked(cx, cy)
                if r is None:
                    placed.append((f"POL {ref}:{num}", round(cx, 2), round(cy, 2)))
                    got += 1
                    break
            if got:
                break
        if not got:
            # diagonals around bbox corners
            for (sx, sy) in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
                cx = px + sx * (hx + 0.45)
                cy = py + sy * (hy + 0.45)
                if (args.apply and w.place(cx, cy) is None) or \
                        (not args.apply and w.blocked(cx, cy) is None):
                    placed.append((f"POL {ref}:{num}", round(cx, 2), round(cy, 2)))
                    got += 1
                    break
        if not got:
            missed.append(f"POL {ref}:{num}")
        npol += got

    # ---- 5.5 thermal stitching DRV8833: grid around J2:6 + module centre ----
    j2_6 = None
    j2_ctr = None
    for fp in b.GetFootprints():
        if fp.GetReference() == "J2":
            for p in fp.Pads():
                if p.GetNumber() == "6":
                    j2_6 = (M.mm(p.GetPosition().x), M.mm(p.GetPosition().y))
            xs = [M.mm(p.GetPosition().x) for p in fp.Pads()]
            ys = [M.mm(p.GetPosition().y) for p in fp.Pads()]
            j2_ctr = ((min(xs) + max(xs)) / 2.0, (min(ys) + max(ys)) / 2.0)
    for (ax, ay) in (j2_6, j2_ctr):
        for dx in (-1.2, 0.0, 1.2):
            for dy in (-1.2, 0.0, 1.2):
                if dx == 0 and dy == 0:
                    continue
                cx, cy = ax + dx, ay + dy
                if (args.apply and w.place(cx, cy) is None) or \
                        (not args.apply and w.blocked(cx, cy) is None):
                    placed.append((f"DRV@({ax:.1f},{ay:.1f})", round(cx, 2), round(cy, 2)))

    # ---- C5/C6 GND-side extras: 2 vias each -------------------------------
    for ref in ("C5", "C6"):
        for fp in b.GetFootprints():
            if fp.GetReference() != ref:
                continue
            for p in fp.Pads():
                if p.GetNetname() != "GND":
                    continue
                px, py = M.mm(p.GetPosition().x), M.mm(p.GetPosition().y)
                got = try_ring(px, py, f"{ref}:2-extra", want=2)
                if got < 2:
                    missed.append(f"{ref}:2 extra ({got}/2)")

    # ---- 5.6 mesh: ~5 mm grid inside pour area ----------------------------
    nmesh = 0
    from PIL import Image
    loop, holes = M.extract_outline(b)
    # pour mask = outline inset ~0.5, M2 exclusion r2.7
    mask_img = Image.new("1", (1, 1))
    import numpy as np
    ox = 100.0
    oy = 57.0
    sc = 10.0   # 0.1 mm cells — coarser than router, fine for grid tests
    wpx = int((192.0 - ox) * sc)
    hpx = int((141.0 - oy) * sc)
    mask = np.zeros((hpx, wpx), dtype=bool)
    img = Image.new("1", (wpx, hpx), 0)
    from PIL import ImageDraw
    dr = ImageDraw.Draw(img)
    pts = [((x - ox) * sc, (y - oy) * sc) for (x, y) in loop]
    dr.polygon(pts, fill=1)
    for (hx, hy, hr) in holes:
        cx, cy = (hx - ox) * sc, (hy - oy) * sc
        rr = (hr + 0.5 + 1.5) * sc
        dr.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=0)
    mask = np.array(img, dtype=bool)

    for gx in [ox + GRID * i for i in range(int((192 - ox) / GRID))]:
        for gy in [oy + GRID * j for j in range(int((141 - oy) / GRID))]:
            ix, iy = int((gx - ox) * sc), int((gy - oy) * sc)
            if not (0 <= iy < hpx and 0 <= ix < wpx) or not mask[iy, ix]:
                continue
            if (args.apply and w.place(gx, gy) is None) or \
                    (not args.apply and w.blocked(gx, gy) is None):
                placed.append(("mesh", round(gx, 2), round(gy, 2)))
                nmesh += 1

    if args.apply:
        pcbnew.SaveBoard(args.board, b)

    print(f"placed: {len(placed)} (POL={npol}, mesh={nmesh})")
    if missed:
        print("MISSED pads:", missed)
    if args.apply:
        print("saved ->", args.board)
    else:
        print("dry run — nothing written (use --apply)")


if __name__ == "__main__":
    main()
