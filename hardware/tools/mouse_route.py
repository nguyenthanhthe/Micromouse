#!/usr/bin/env python3
"""Mircomouse routing toolkit.

  * exact board geometry extraction (outline polygon + M2 holes) from Edge.Cuts
  * clearance-correct rasteriser (precomputed edge / hole distance fields)
  * 8-direction (45 deg) A* maze router with turn penalty and goal field
  * path simplification + 45-degree corner mitring
  * track / via commit helpers

Deliberately a *guided* router: corridors come from PLAN.md, endpoints come from
real pad centres, and every route is verified against the real DRC engine.
"""
import heapq
import math
from collections import defaultdict

import numpy as np
import pcbnew

GRID = 0.05        # mm per raster cell
EDGE_CLEAR = 0.5   # copper-to-board-edge minimum (PLAN.md sec.2)
HOLE_CLEAR = 1.5   # copper-to-M2-hole-edge minimum (PLAN.md sec.2)
SAFE = 0.10        # raster discretisation safety margin (mm) — covers PIL
                   # polygon fill + int-truncation + chamfer-EDT error (~2-3 cells)
INF = np.float32(1e6)
SQ2 = np.float32(1.41421356)


def mm(v):
    return round(pcbnew.ToMM(v), 4)


def _pt(v):
    return (pcbnew.ToMM(v.x), pcbnew.ToMM(v.y))


# --------------------------------------------------------------------------- #
# Board outline
# --------------------------------------------------------------------------- #
def extract_outline(board):
    """Return (loop_points, hole_circles) from Edge.Cuts."""
    segs, circles = [], []
    for d in board.GetDrawings():
        if d.GetLayer() != pcbnew.Edge_Cuts:
            continue
        st = d.GetShape()
        if st == pcbnew.SHAPE_T_SEGMENT:
            segs.append((_pt(d.GetStart()), _pt(d.GetEnd())))
        elif st == pcbnew.SHAPE_T_ARC:
            c = _pt(d.GetCenter())
            r = mm(d.GetRadius())
            a0 = d.GetArcAngleStart().AsDegrees()
            da = d.GetArcAngle().AsDegrees()
            n = max(4, int(abs(da) / 5.0) + 1)
            pts = []
            for i in range(n + 1):
                a = math.radians(a0 + da * i / n)
                pts.append((c[0] + r * math.cos(a), c[1] + r * math.sin(a)))
            for i in range(len(pts) - 1):
                segs.append((pts[i], pts[i + 1]))
        elif st == pcbnew.SHAPE_T_CIRCLE:
            c = _pt(d.GetStart())
            circles.append((c[0], c[1], mm(d.GetRadius())))

    key = lambda p: (round(p[0], 3), round(p[1], 3))
    adj = defaultdict(list)
    remaining = set()
    for a, b in segs:
        adj[key(a)].append(key(b))
        adj[key(b)].append(key(a))
        remaining.add((key(a), key(b)))
        remaining.add((key(b), key(a)))

    loop = []
    if adj:
        start = next(iter(adj))
        cur, prev, guard = start, None, 0
        while guard < 100000:
            guard += 1
            loop.append(cur)
            nxt = None
            for k in adj[cur]:
                if k != prev and (cur, k) in remaining:
                    nxt = k
                    break
            if nxt is None:
                for k in adj[cur]:
                    if (cur, k) in remaining:
                        nxt = k
                        break
            if nxt is None:
                break
            remaining.discard((cur, nxt))
            remaining.discard((nxt, cur))
            prev, cur = cur, nxt
            if cur == start:
                break
    return loop, circles


# --------------------------------------------------------------------------- #
# Net class lookup
# --------------------------------------------------------------------------- #
def netclass_table(board):
    """netname -> (class_name, width_mm, clearance_mm)"""
    ns = board.GetDesignSettings().m_NetSettings
    out = {}
    for code, net in board.GetNetsByNetcode().items():
        name = net.GetNetname()
        if not name:
            continue
        nc = ns.GetEffectiveNetClass(name)
        out[name] = (nc.GetName(), mm(nc.GetTrackWidth()), mm(nc.GetClearance()))
    return out


# --------------------------------------------------------------------------- #
# Distance transform
# --------------------------------------------------------------------------- #
def edt(mask, maxd):
    """Iterative chamfer distance (in cells) from every True cell of `mask`."""
    d = np.where(mask, np.float32(0), INF).astype(np.float32)
    for _ in range(int(maxd) + 1):
        p = np.pad(d, 1, constant_values=INF)
        nb = np.minimum.reduce([
            p[:-2, 1:-1] + 1.0, p[2:, 1:-1] + 1.0,
            p[1:-1, :-2] + 1.0, p[1:-1, 2:] + 1.0,
            p[:-2, :-2] + SQ2, p[:-2, 2:] + SQ2,
            p[2:, :-2] + SQ2, p[2:, 2:] + SQ2,
        ])
        nd = np.minimum(d, nb)
        if not np.any(nd < d):
            break
        d = nd
    return d


# --------------------------------------------------------------------------- #
# Raster
# --------------------------------------------------------------------------- #
class Raster:
    """Board raster at GRID resolution with precomputed keepout distance fields."""

    def __init__(self, board, outline, holes, keepouts=()):
        from PIL import Image, ImageDraw
        self.board = board
        self.outline = outline
        self.holes = list(holes)
        self.keepouts = list(keepouts)
        self.scale = 1.0 / GRID

        bb = board.GetBoardEdgesBoundingBox()
        self.ox = mm(bb.GetX()) - 1.0
        self.oy = mm(bb.GetY()) - 1.0
        self.w = int((mm(bb.GetWidth()) + 2.0) * self.scale) + 2
        self.h = int((mm(bb.GetHeight()) + 2.0) * self.scale) + 2

        # board interior mask
        img = Image.new("1", (self.w, self.h), 0)
        dr = ImageDraw.Draw(img)
        dr.polygon([self._to_px(x, y) for x, y in outline], fill=1)
        for cx, cy, r in self.holes:
            px, py = self._to_px(cx, cy)
            rr = r * self.scale
            dr.ellipse([px - rr, py - rr, px + rr, py + rr], fill=0)
        self.inside = np.array(img, dtype=bool)

        # distance to board edge (cells)
        self.d_edge = edt(~self.inside, 60)

        # distance to M2 hole edge (cells), computed locally per hole
        self.d_hole = np.full((self.h, self.w), INF, dtype=np.float32)
        for cx, cy, r in self.holes:
            span = int((HOLE_CLEAR + 1.5) * self.scale) + 4
            px, py = int((cx - self.ox) * self.scale), int((cy - self.oy) * self.scale)
            x0, y0 = max(0, px - span), max(0, py - span)
            x1, y1 = min(self.w, px + span), min(self.h, py + span)
            if x1 <= x0 or y1 <= y0:
                continue
            hm = Image.new("1", (x1 - x0, y1 - y0), 0)
            hd = ImageDraw.Draw(hm)
            rr = r * self.scale
            hd.ellipse([px - x0 - rr, py - y0 - rr, px - x0 + rr, py - y0 + rr], fill=1)
            sub = np.array(hm, dtype=bool)
            self.d_hole[y0:y1, x0:x1] = np.minimum(
                self.d_hole[y0:y1, x0:x1], edt(sub, span + 2))

    def _to_px(self, x, y):
        return ((x - self.ox) * self.scale, (y - self.oy) * self.scale)

    # ---------------------------------------------------------------- window
    def window(self, x0, y0, x1, y1):
        px0 = max(0, int((x0 - self.ox) * self.scale) - 2)
        py0 = max(0, int((y0 - self.oy) * self.scale) - 2)
        px1 = min(self.w, int((x1 - self.ox) * self.scale) + 3)
        py1 = min(self.h, int((y1 - self.oy) * self.scale) + 3)
        wox = self.ox + px0 / self.scale
        woy = self.oy + py0 / self.scale
        return px0, py0, px1, py1, wox, woy

    def free_mask(self, net, width, clearance, netcls, extra_keepouts=(),
                  edge_extra=0.0):
        """Full-board boolean free mask for `net` at `width`/`clearance`.

        `edge_extra` widens only the board-edge / mounting-hole keepout
        (never pad clearance) so dense corridors can still be routed.
        """
        from PIL import Image, ImageDraw
        half = width / 2.0
        half_eff = half + SAFE

        need_edge = (EDGE_CLEAR + half_eff + edge_extra) * self.scale
        need_hole = (HOLE_CLEAR + half_eff + edge_extra) * self.scale
        free = self.inside & (self.d_edge > need_edge) & (self.d_hole > need_hole)

        def cls_clear(nm):
            c = netcls.get(nm)
            return c[2] if c else 0.25

        obs = Image.new("1", (self.w, self.h), 0)
        dr = ImageDraw.Draw(obs)

        for fp in self.board.GetFootprints():
            for p in fp.Pads():
                pnet = p.GetNetname()
                if pnet == net or not p.IsOnLayer(pcbnew.F_Cu):
                    continue
                req = max(clearance, cls_clear(pnet)) + half_eff
                bb = p.GetBoundingBox()
                bx0, by0 = mm(bb.GetX()), mm(bb.GetY())
                bx1, by1 = mm(bb.GetRight()), mm(bb.GetBottom())
                if p.GetShape() == pcbnew.PAD_SHAPE_CIRCLE:
                    pos = p.GetPosition()
                    cx, cy = mm(pos.x), mm(pos.y)
                    r = mm(p.GetSize().x) / 2.0 + req
                    a = self._to_px(cx, cy)
                    rr = r * self.scale
                    dr.ellipse([a[0] - rr, a[1] - rr, a[0] + rr, a[1] + rr], fill=1)
                else:
                    a = self._to_px(bx0 - req, by0 - req)
                    b = self._to_px(bx1 + req, by1 + req)
                    dr.rectangle([a[0], a[1], b[0], b[1]], fill=1)

        for t in self.board.GetTracks():
            tnet = t.GetNetname()
            if tnet == net:
                continue
            req = max(clearance, cls_clear(tnet)) + half_eff
            if t.Type() == pcbnew.PCB_VIA_T or isinstance(t, pcbnew.PCB_VIA):
                pos = t.GetPosition()
                cx, cy = mm(pos.x), mm(pos.y)
                r = mm(t.GetWidth(pcbnew.F_Cu)) / 2.0 + req
                a = self._to_px(cx, cy)
                rr = r * self.scale
                dr.ellipse([a[0] - rr, a[1] - rr, a[0] + rr, a[1] + rr], fill=1)
                continue
            if not t.IsOnLayer(pcbnew.F_Cu):
                continue
            s, e = t.GetStart(), t.GetEnd()
            a = self._to_px(mm(s.x), mm(s.y))
            b = self._to_px(mm(e.x), mm(e.y))
            lw = max(1.0, (mm(t.GetWidth()) / 2.0 + req) * 2 * self.scale)
            dr.line([a[0], a[1], b[0], b[1]], fill=1, width=int(round(lw)))

        free &= ~np.array(obs, dtype=bool)

        for (kx0, ky0, kx1, ky1) in list(self.keepouts) + list(extra_keepouts):
            a = self._to_px(kx0, ky0)
            b = self._to_px(kx1, ky1)
            ix0 = max(0, int(a[0])); iy0 = max(0, int(a[1]))
            ix1 = min(self.w, int(b[0]) + 1); iy1 = min(self.h, int(b[1]) + 1)
            if ix1 > ix0 and iy1 > iy0:
                free[iy0:iy1, ix0:ix1] = False
        return free


# --------------------------------------------------------------------------- #
# A*
# --------------------------------------------------------------------------- #
NEI = [(1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0),
       (1, 1, SQ2), (1, -1, SQ2), (-1, 1, SQ2), (-1, -1, SQ2)]


def astar(free, starts, goals, turn_penalty=0.30, goal_field=None, max_expand=4_000_000,
          deadline_s=300.0):
    """8-direction A* over a bool free grid.

    starts/goals: iterable of (ix, iy). Returns list of (ix, iy) or None.
    Flat numpy state arrays (pid = iy*W + ix); the dict/tuple version took
    >20 min to exhaustively flood a 3M-cell board on an unreachable edge.
    """
    import time as _time
    H, W = free.shape
    gset = {int(y) * W + int(x) for (x, y) in goals}
    starts = [s for s in starts if 0 <= s[0] < W and 0 <= s[1] < H]
    if not starts:
        return None

    g = np.full(H * W, np.inf)
    came = np.full(H * W, -1, dtype=np.int64)
    pq = []
    tie = 0
    for s in starts:
        if free[s[1], s[0]]:
            pid = s[1] * W + s[0]
            g[pid] = 0.0
            h = goal_field[s[1], s[0]] if goal_field is not None else 0.0
            heapq.heappush(pq, (h, tie, pid, 0, 0))
            tie += 1
    if not pq:
        return None

    best = None
    expanded = 0
    t0 = _time.monotonic()
    while pq:
        f, _, pid, pdx, pdy = heapq.heappop(pq)
        if pid in gset:
            best = pid
            break
        gc = g[pid]
        if not np.isfinite(gc):
            continue
        expanded += 1
        if expanded > max_expand:
            break
        if expanded % 20000 == 0 and _time.monotonic() - t0 > deadline_s:
            break
        cx = pid % W
        cy = pid // W
        for dx, dy, cost in NEI:
            nx, ny = cx + dx, cy + dy
            if not (0 <= nx < W and 0 <= ny < H):
                continue
            if not free[ny, nx]:
                continue
            if dx and dy:
                # never cut a blocked corner diagonally
                if not (free[cy, nx] and free[ny, cx]):
                    continue
            ng = gc + cost + (turn_penalty if (pdx or pdy) and (dx, dy) != (pdx, pdy) else 0.0)
            nb = ny * W + nx
            if ng < g[nb] - 1e-9:
                g[nb] = ng
                came[nb] = pid
                h = goal_field[ny, nx] if goal_field is not None else 0.0
                heapq.heappush(pq, (ng + h, tie, nb, dx, dy))
                tie += 1
    if best is None:
        return None
    path = []
    cur = best
    while cur >= 0:
        path.append((int(cur % W), int(cur // W)))
        cur = int(came[cur])
    path.reverse()
    return path


def cells_to_points(path, ox, oy):
    return [(ox + (ix + 0.5) * GRID, oy + (iy + 0.5) * GRID) for ix, iy in path]


def simplify(points):
    if len(points) < 3:
        return list(points)
    out = [points[0]]
    for i in range(1, len(points) - 1):
        a, b, c = out[-1], points[i], points[i + 1]
        cross = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(cross) > 1e-9:
            out.append(b)
    out.append(points[-1])
    return out


def chamfer_corners(pts, size=0.35):
    """Replace right-angle corners with 45-degree miters."""
    if len(pts) < 3:
        return list(pts)
    out = [pts[0]]
    for i in range(1, len(pts) - 1):
        a, b, c = out[-1], pts[i], pts[i + 1]
        v1 = (b[0] - a[0], b[1] - a[1])
        v2 = (c[0] - b[0], c[1] - b[1])
        l1, l2 = math.hypot(*v1), math.hypot(*v2)
        if l1 < 1e-9 or l2 < 1e-9:
            continue
        dot = max(-1.0, min(1.0, (v1[0] * v2[0] + v1[1] * v2[1]) / (l1 * l2)))
        ang = math.degrees(math.acos(dot))
        if abs(ang - 90.0) < 2.0:
            d = min(size, l1 * 0.4, l2 * 0.4)
            u1 = (v1[0] / l1, v1[1] / l1)
            u2 = (v2[0] / l2, v2[1] / l2)
            out.append((b[0] - u1[0] * d, b[1] - u1[1] * d))
            out.append((b[0] + u2[0] * d, b[1] + u2[1] * d))
        else:
            out.append(b)
    out.append(pts[-1])
    return out


def snap45(pts, tol=0.12):
    """Nudge near-45/90 degree segments to be exactly so."""
    for _ in range(3):
        changed = False
        for i in range(len(pts) - 1):
            x1, y1 = pts[i]
            x2, y2 = pts[i + 1]
            dx, dy = x2 - x1, y2 - y1
            adx, ady = abs(dx), abs(dy)
            if adx < 1e-6 or ady < 1e-6:
                continue
            if abs(adx - ady) < tol:
                m = (adx + ady) / 2.0
                sx = math.copysign(m, dx)
                sy = math.copysign(m, dy)
                pts[i + 1] = (x1 + sx, y1 + sy)
                changed = True
        if not changed:
            break
    return pts


# --------------------------------------------------------------------------- #
# Post-geometry validation
# --------------------------------------------------------------------------- #
def edge_primitives(board):
    """Exact Edge.Cuts geometry: ('line', (x1,y1,x2,y2)) and
    ('arc', (x1,y1,x2,y2,cx,cy,r)) in mm — arcs kept analytic (the raster
    polygonisation is ~0.1 mm coarse and must not be the validation oracle)."""
    prims = []
    for d in board.GetDrawings():
        if d.GetLayer() != pcbnew.Edge_Cuts:
            continue
        st = d.GetShape()
        if st == pcbnew.SHAPE_T_SEGMENT:
            s, e = _pt(d.GetStart()), _pt(d.GetEnd())
            prims.append(("line", (s[0], s[1], e[0], e[1])))
        elif st == pcbnew.SHAPE_T_ARC:
            s, e = _pt(d.GetStart()), _pt(d.GetEnd())
            c = _pt(d.GetCenter())
            r = mm(d.GetRadius())
            prims.append(("arc", (s[0], s[1], e[0], e[1], c[0], c[1], r)))
    return prims


def _d2line(px, py, x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0,
                                         ((px - x1) * dx + (py - y1) * dy) / l2))
    return math.hypot(px - (x1 + t * dx), py - (y1 + t * dy))


def _ang(pt, c):
    return math.atan2(pt[1] - c[1], pt[0] - c[0])


def _ang_in_arc(a, a1, am, a2):
    """Is angle a inside the arc a1->a2 passing through midpoint am?"""
    def rel(t, r):
        # signed CCW distance in radians, wrapped
        return (t - r) % (2 * math.pi)
    span = rel(a2, a1)
    midpos = rel(am, a1)
    apos = rel(a, a1)
    if span <= math.pi:
        return midpos <= span and apos <= span
    # major arc
    return apos <= span


def _d2arc(px, py, x1, y1, x2, y2, cx, cy, r, xmid=None, ymid=None):
    d_c = math.hypot(px - cx, py - cy)
    a = math.atan2(py - cy, px - cx)
    a1 = math.atan2(y1 - cy, x1 - cx)
    a2 = math.atan2(y2 - cy, x2 - cx)
    if xmid is not None:
        am = math.atan2(ymid - cy, xmid - cx)
    else:
        am = (a1 + a2) / 2.0
    if _ang_in_arc(a, a1, am, a2):
        return abs(d_c - r)
    return min(math.hypot(px - x1, py - y1), math.hypot(px - x2, py - y2))


def point_edge_dist(px, py, prims):
    best = 1e9
    for t, a in prims:
        if t == "line":
            best = min(best, _d2line(px, py, *a))
        else:
            best = min(best, _d2arc(px, py, *a))
    return best


def polyline_edge_violations_exact(prims, pts, width, endpoints=(),
                                   exempt=1.2, margin=0.03):
    """Exact-rule edge check: track EDGE (centre - width/2) must clear every
    Edge.Cuts primitive by EDGE_CLEAR. Returns violation list.

    KiCad measures to the INNER side of the edge stroke (default width 0.15),
    so the required centre distance includes the half-stroke allowance.
    """
    need = width / 2.0 + EDGE_CLEAR + margin + 0.08     # 0.08 covers 0.075 half-stroke
    bad = []
    for i in range(len(pts) - 1):
        (x1, y1), (x2, y2) = pts[i], pts[i + 1]
        n = max(2, int(math.ceil(math.dist(pts[i], pts[i + 1]) / 0.05)))
        for k in range(n + 1):
            t = k / n
            x = x1 + (x2 - x1) * t
            y = y1 + (y2 - y1) * t
            if any(math.dist((x, y), e) < exempt for e in endpoints):
                continue
            d = point_edge_dist(x, y, prims)
            if d < need:
                bad.append((round(x, 3), round(y, 3), round(d - need, 3)))
    return bad


def polyline_hole_violations_exact(holes, pts, width, endpoints=(),
                                   exempt=1.2, margin=0.03):
    """M2-hole copper keep-out: centre must clear hole edge by HOLE_CLEAR."""
    need = width / 2.0 + HOLE_CLEAR + margin
    bad = []
    for i in range(len(pts) - 1):
        (x1, y1), (x2, y2) = pts[i], pts[i + 1]
        n = max(2, int(math.ceil(math.dist(pts[i], pts[i + 1]) / 0.05)))
        for k in range(n + 1):
            t = k / n
            x = x1 + (x2 - x1) * t
            y = y1 + (y2 - y1) * t
            if any(math.dist((x, y), e) < exempt for e in endpoints):
                continue
            for (hx, hy, hr) in holes:
                if math.hypot(x - hx, y - hy) - hr < need:
                    bad.append((round(x, 3), round(y, 3),
                                round(math.hypot(x - hx, y - hy) - hr - need, 3)))
    return bad


# --------------------------------------------------------------------------- #
# Commit helpers
# --------------------------------------------------------------------------- #
def add_track(board, netname, width, pts, layer=pcbnew.F_Cu):
    net = board.FindNet(netname)
    n = 0
    for i in range(len(pts) - 1):
        (x1, y1), (x2, y2) = pts[i], pts[i + 1]
        if abs(x1 - x2) < 1e-6 and abs(y1 - y2) < 1e-6:
            continue
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(pcbnew.VECTOR2I_MM(x1, y1))
        t.SetEnd(pcbnew.VECTOR2I_MM(x2, y2))
        t.SetWidth(pcbnew.FromMM(width))
        t.SetLayer(layer)
        if net:
            t.SetNet(net)
        board.Add(t)
        n += 1
    return n


def add_via(board, netname, x, y, dia=0.6, drill=0.3):
    net = board.FindNet(netname)
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(pcbnew.VECTOR2I_MM(x, y))
    v.SetWidth(pcbnew.FromMM(dia))
    v.SetDrill(pcbnew.FromMM(drill))
    vt = getattr(pcbnew, "VIATYPE_THROUGH", None)  # absent in KiCad 10 API
    if vt is not None:
        v.SetViaType(vt)
    v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
    if net:
        v.SetNet(net)
    board.Add(v)
    return v


# --------------------------------------------------------------------------- #
# High-level: route one net between pad groups
# --------------------------------------------------------------------------- #
def pad_cells(raster, board, netname, pads):
    """Map (ref, padnum) list -> list of grid cells at pad centres."""
    out = []
    idx = {}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            idx[(fp.GetReference(), p.GetNumber())] = p
    for ref, num in pads:
        p = idx.get((ref, num))
        if p is None:
            continue
        pos = p.GetPosition()
        cx, cy = mm(pos.x), mm(pos.y)
        ix = int((cx - raster.ox) / GRID)
        iy = int((cy - raster.oy) / GRID)
        out.append((ix, iy))
    return out


def nearest_free(free, cell, radius=30):
    """Nearest free cell to `cell` within `radius` cells (spiral search)."""
    H, W = free.shape
    cx, cy = cell
    if 0 <= cx < W and 0 <= cy < H and free[cy, cx]:
        return cell
    for r in range(1, radius + 1):
        best = None
        for dx in range(-r, r + 1):
            for dy in (-r, r):
                for (x, y) in ((cx + dx, cy + dy), (cx + dy, cy + dx)):
                    if 0 <= x < W and 0 <= y < H and free[y, x]:
                        d = (x - cx) ** 2 + (y - cy) ** 2
                        if best is None or d < best[0]:
                            best = (d, (x, y))
        if best:
            return best[1]
    return None
