#!/usr/bin/env python3
"""pocket2l.py — two-layer A* for the J2 motor pocket (Phase 2, M2).

The pocket (J2 left column rows 3/5/7/9 behind the passive wall, J7 south /
J8 north anchors) has no planar single-layer solution.  This router searches
F.Cu + B.Cu with a per-via cost and a B.Cu length penalty, so it only straps
layers where the planar puzzle is impossible — the PLAN §3 deviation mechanism,
solved exhaustively instead of by hand.  It then emits a PLAN-compatible JSON
that phase2_motors.py --plan-file validates (analytic KiCad-model checker) and
installs.

Window x 108-132, y 70-122 at 0.1mm.  Obstacles: all non-MOT copper.  F-layer
mask blocks by pad copper + class clearance; B-layer mask blocks PTH pads only
by their hole (drill) and SMD/B pads by copper, tracks per layer, via rings on
both layers; M2 holes and exact Edge.Cuts on both layers.

Usage: python.exe pocket2l.py --order MOT_L_P,MOT_L_N,MOT_R_P,MOT_R_N
"""
import argparse
import heapq
import json
import math
import sys
import time as _time
from collections import deque

import numpy as np
import pcbnew

sys.path.insert(0, __file__.rsplit("/", 1)[0].replace("\\", "/"))
import mouse_route as M  # noqa: E402

BOARD = "hardware/Mircomouse.kicad_pcb"
G = 0.10
WX = (108.0, 132.0)
WY = (70.0, 122.0)
W_MOT = 0.80
VIA_COST = 6.0
B_PENALTY = 4.0
SAFE = 0.06
MOT = ["MOT_L_P", "MOT_L_N", "MOT_R_P", "MOT_R_N"]
NEI = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]


class Win:
    def __init__(self, w, h):
        self.w, self.h = w, h

    def px(self, x, y):
        return int(round((x - WX[0]) / G)), int(round((y - WY[0]) / G))

    def mm_pt(self, i, j):
        return WX[0] + i * G, WY[0] + j * G


def build_masks(board, net, win, nc, exempt=()):
    fF = np.ones((win.h, win.w), dtype=bool)
    fB = np.ones((win.h, win.w), dtype=bool)
    prims = M.edge_primitives(board)
    _, holes = M.extract_outline(board)
    ii, jj = np.mgrid[0:win.h, 0:win.w]
    xs = WX[0] + ii * G
    ys = WY[0] + jj * G

    need_e = 0.5 + W_MOT / 2.0 + SAFE
    edge_bad = np.zeros((win.h, win.w), dtype=bool)
    for j in range(0, win.h, 2):
        for i in range(0, win.w, 2):
            x, y = win.mm_pt(i, j)
            if M.point_edge_dist(x, y, prims) - 0.075 - W_MOT / 2.0 < need_e:
                edge_bad[j:j + 2, i:i + 2] = True
    fF &= ~edge_bad
    fB &= ~edge_bad
    for (hx, hy, hr) in holes or []:
        bad = np.hypot(xs - hx, ys - hy) - hr - W_MOT / 2.0 < 1.5 + SAFE
        fF &= ~bad
        fB &= ~bad

    def block(mask, cx, cy, rw, rh):
        # clamp every bound >=0: items west/north of the window give negative
        # raw indices and a Python slice would wrap (mask[0:-65] = rows 0..h-65)
        x0 = max(0, int((cx - rw - WX[0]) / G))
        x1 = min(win.w, max(0, int((cx + rw - WX[0]) / G) + 1))
        y0 = max(0, int((cy - rh - WY[0]) / G))
        y1 = min(win.h, max(0, int((cy + rh - WY[0]) / G) + 1))
        mask[y0:y1, x0:x1] = False

    for fp in board.GetFootprints():
        for p in fp.Pads():
            pn = p.GetNetname()
            if pn == net and (M.mm(p.GetPosition().x),
                              M.mm(p.GetPosition().y)) in exempt:
                continue
            if pn == net:
                continue
            pos = p.GetPosition()
            cx, cy = M.mm(pos.x), M.mm(pos.y)
            sz = p.GetSize()
            pw, ph = M.mm(sz.x) / 2.0, M.mm(sz.y) / 2.0
            ds = p.GetDrillSize()
            d = pcbnew.ToMM(max(ds.x, ds.y)) if ds else 0.0
            req = max(0.25, nc.get(pn, ("", 0, 0.25))[2]) + W_MOT / 2.0 + SAFE
            if p.IsOnLayer(pcbnew.F_Cu):
                block(fF, cx, cy, pw + req, ph + req)
            if d > 0:
                block(fB, cx, cy, d / 2.0 + req, d / 2.0 + req)
            elif p.IsOnLayer(pcbnew.B_Cu):
                block(fB, cx, cy, pw + req, ph + req)
    for t in board.GetTracks():
        tn = t.GetNetname()
        if tn == net:
            continue
        req = max(0.25, nc.get(tn, ("", 0, 0.25))[2]) + W_MOT / 2.0 + SAFE
        pos = t.GetPosition() if isinstance(t, pcbnew.PCB_VIA) else None
        if pos is not None:
            cx, cy = M.mm(pos.x), M.mm(pos.y)
            rr = pcbnew.ToMM(t.GetWidth(pcbnew.F_Cu)) / 2.0 + req
            block(fF, cx, cy, rr, rr)
            block(fB, cx, cy, rr, rr)
            continue
        s, e = t.GetStart(), t.GetEnd()
        onF = t.IsOnLayer(pcbnew.F_Cu)
        onB = t.IsOnLayer(pcbnew.B_Cu)
        mask = fF if onF else fB if onB else None
        if mask is None:
            continue
        x1, y1 = M.mm(s.x), M.mm(s.y)
        x2, y2 = M.mm(e.x), M.mm(e.y)
        n = max(2, int(math.hypot(x2 - x1, y2 - y1) / G))
        rw = pcbnew.ToMM(t.GetWidth()) / 2.0 + req
        for k in range(n + 1):
            block(mask, x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n,
                  rw, rw)
    return fF, fB


def free_cell(fF, fB, c):
    q = deque([c])
    seen = {c}
    while q:
        i, j = q.popleft()
        if (fF[j, i], fB[j, i]) != (False, False):
            layer = 0 if fF[j, i] else 1
            return i, j, layer
        for di, dj in NEI:
            n = (i + di, j + dj)
            if n not in seen:
                seen.add(n)
                q.append(n)
    return None


def path_from_pq(fF, fB, s, g, win, max_expand=2_000_000, deadline_s=180.0):
    """Flat-array A* over (layer, j, i); s/g are (i, j[, layer])."""
    W, H = win.w, win.h
    HW = H * W
    gi = np.full((2, H, W), np.inf)
    par = np.full((2, H, W), -1, dtype=np.int64)
    visited = np.zeros((2, H, W), dtype=bool)
    h0 = math.hypot(g[0] - s[0], g[1] - s[1]) * G
    pq = [(h0, 0.0, s[2] * HW + s[1] * W + s[0])]
    gi[s[2], s[1], s[0]] = 0.0
    n_exp = 0
    t0 = _time.monotonic()

    def decode(pid):
        l = pid // HW
        r = pid % HW
        return l, r // W, r % W

    while pq:
        _, gcur, pid = heapq.heappop(pq)
        if visited.flat[pid]:
            continue
        visited.flat[pid] = True
        n_exp += 1
        if n_exp % 20000 == 0 and _time.monotonic() - t0 > deadline_s:
            return "TIMEOUT"
        if n_exp > max_expand:
            return None
        l, j, i = decode(pid)
        if (i, j) == (g[0], g[1]):
            out = [pid]
            cur = pid
            while True:
                p = int(par.flat[cur])
                if p < 0:
                    break
                out.append(p)
                cur = p
            path = [(decode(q)[2], decode(q)[1], decode(q)[0])
                    for q in out[::-1]]
            return path
        m = fF if l == 0 else fB
        mult = B_PENALTY if l == 1 else 1.0
        for di, dj in NEI:
            ni, nj = i + di, j + dj
            if not (0 <= ni < W and 0 <= nj < H and m[nj, ni]):
                continue
            step = G * math.hypot(di, dj) * mult
            ns = gcur + step
            if ns < gi[l, nj, ni] - 1e-9:
                gi[l, nj, ni] = ns
                par[l, nj, ni] = pid
                heapq.heappush(pq, (ns + math.hypot(g[0] - ni, g[1] - nj) *
                                    G, ns, l * HW + nj * W + ni))
        if fF[j, i] and fB[j, i]:
            nl = 1 - l
            ns = gcur + VIA_COST
            if ns < gi[nl, j, i] - 1e-9:
                gi[nl, j, i] = ns
                par[nl, j, i] = pid
                heapq.heappush(pq, (ns + math.hypot(g[0] - i, g[1] - j) * G,
                                    ns, nl * HW + j * W + i))
    return None


def cross(a, b, c):
    return (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])


def rdp(pts, eps):
    """Iterative Ramer-Douglas-Peucker; keeps endpoints."""
    if len(pts) < 3:
        return pts
    keep = [False] * len(pts)
    keep[0] = keep[-1] = True
    stack = [(0, len(pts) - 1)]
    while stack:
        a, b = stack.pop()
        if b <= a + 1:
            continue
        ax, ay = pts[a]
        bx, by = pts[b]
        dx, dy = bx - ax, by - ay
        L = math.hypot(dx, dy) or 1e-9
        worst, wi = -1.0, -1
        for k in range(a + 1, b):
            px, py = pts[k]
            d = abs((px - ax) * dy - (py - ay) * dx) / L
            if d > worst:
                worst, wi = d, k
        if worst > eps:
            keep[wi] = True
            stack.append((a, wi))
            stack.append((wi, b))
    return [p for p, k in zip(pts, keep) if k]


def simplify_l(path, win):
    groups = []
    for (i, j, l) in path:
        p = win.mm_pt(i, j)
        p = (round(p[0], 2), round(p[1], 2))
        if not groups or groups[-1][0] != l:
            groups.append([l, [p]])
        elif groups[-1][1][-1] != p:
            groups[-1][1].append(p)
    vias = [groups[k][1][-1] for k in range(len(groups) - 1)]
    chains = []
    for l, pts in groups:
        out = []
        for p in pts:
            while len(out) >= 2 and abs(cross(out[-2], out[-1], p)) < 1e-6:
                out.pop()
            out.append(p)
        out = rdp(out, 0.06)
        chains.append((["F.Cu", "B.Cu"][l], out))
    return chains, vias


def main():
    global VIA_COST, B_PENALTY, SAFE
    ap = argparse.ArgumentParser()
    ap.add_argument("--order", default="MOT_L_P,MOT_L_N,MOT_R_P,MOT_R_N")
    ap.add_argument("--out", default="pocket_plan.json")
    ap.add_argument("--vias", type=float, default=VIA_COST)
    ap.add_argument("--bpen", type=float, default=B_PENALTY)
    ap.add_argument("--safe", type=float, default=SAFE)
    ap.add_argument("--board", default=BOARD)
    ap.add_argument("--purge-start", action="store_true",
                    help="drop existing MOT copper from the in-memory board "
                         "before solving (search a fresh plan; never saved)")
    args = ap.parse_args()
    VIA_COST = args.vias
    B_PENALTY = args.bpen

    board = pcbnew.LoadBoard(args.board)
    if args.purge_start:
        rm = [t for t in board.GetTracks() if t.GetNetname() in MOT]
        for t in rm:
            board.Remove(t)
        print(f"purged {len(rm)} MOT items in-memory", flush=True)
    nc = M.netclass_table(board)
    win = Win(int((WX[1] - WX[0]) / G) + 1, int((WY[1] - WY[0]) / G) + 1)
    padpos = {}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetNetname() in MOT:
                pos = p.GetPosition()
                padpos.setdefault(p.GetNetname(), []).append(
                    (M.mm(pos.x), M.mm(pos.y)))

    order = [n.strip() for n in args.order.split(",")]
    result = {}
    for net in order:
        pp = padpos[net]
        fF, fB = build_masks(board, net, win, nc, exempt=set(pp))
        c0 = win.px(*pp[0])
        c1 = win.px(*pp[1])
        s = (c0[0], c0[1], 0)
        g = (c1[0], c1[1], 0)
        if s is None or g is None:
            print(f"{net}: pad not reachable ({s}/{g})")
            sys.exit(2)
        _t0 = _time.monotonic()
        path = path_from_pq(fF, fB, s, g, win)
        _tnet = _time.monotonic() - _t0
        if path == "TIMEOUT":
            print(f"{net}: A* TIMEOUT ({_tnet:.0f}s)", flush=True)
            sys.exit(3)
        if path is None:
            print(f"{net}: NO PATH after {_tnet:.0f}s (window too tight?)",
                  flush=True)
            sys.exit(2)
        chains, vias = simplify_l(path, win)
        # pad centers can sit off the 0.1mm grid (odd 2.54 rows): pin the
        # first/last point to the exact centers so plans terminate on pads
        if chains:
            ly, pts = chains[0]
            pts[0] = (round(pp[0][0], 2), round(pp[0][1], 2))
            ly, pts = chains[-1]
            pts[-1] = (round(pp[1][0], 2), round(pp[1][1], 2))
        nvia = len(vias)
        bseg = sum(sum(math.dist(pts[k], pts[k + 1]) for k in
                       range(len(pts) - 1))
                   for ly, pts in chains if ly == "B.Cu")
        tlen = sum(sum(math.dist(pts[k], pts[k + 1]) for k in
                       range(len(pts) - 1))
                   for ly, pts in chains)
        nseg = sum(len(pts) - 1 for _, pts in chains)
        print(f"{net}: len={tlen:.1f} B={bseg:.1f} vias={nvia} "
              f"segs={nseg} t={_tnet:.0f}s", flush=True)
        result[net] = {"chains": chains, "vias": vias}
        for ly, pts in chains:
            lay = pcbnew.F_Cu if ly == "F.Cu" else pcbnew.B_Cu
            M.add_track(board, net, W_MOT, pts, layer=lay)
        for (vx, vy) in vias:
            M.add_via(board, net, vx, vy)
    json.dump(result, open(args.out, "w"), indent=1)
    tot_v = sum(len(r["vias"]) for r in result.values())
    print(f"total strap links: {tot_v // 2}  ({tot_v} vias) -> {args.out}")


if __name__ == "__main__":
    main()
