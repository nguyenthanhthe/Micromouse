"""Mircomouse M3 — zero-DRC cleanup for hardware/Mircomouse.kicad_pcb.

This is the full reproduction recipe for the board's current state:
0 design-rule errors, 0 unconnected items (30 silkscreen / text warnings remain,
all pre-existing and non-electrical).

It supersedes the earlier version of this file, which stopped at
0 errors / 4 unconnected.  The last four items were closed here.

--------------------------------------------------------------------------
WHY THE LAST FOUR NEEDED GEOMETRY WORK, NOT JUST MORE ROUTING
--------------------------------------------------------------------------
They were not "unrouted" — they were unreachable at this board's legal
clearance (0.25 mm signal, 0.30 mm power/GND).  Measured by BFS over a
0.05 mm grid with exact point-to-segment / rect / circle distances:

* +3V3  R9:1 -> R8:1 -> C8:1.  All three sit in one vertical column at
  x ~ 140.8 with C13:1 / C15:1 / C12:1 in the same column.  C8:1's region
  and R9:1's region overlapped in bbox but shared zero cells, separated by
  the 1.0 mm +BATT trunk and the C13/C15 pads.
* BTN_START  C13:1 -> U1:20.  The two regions touched, but only at cells
  where a 0.6 mm via could not fit; with 0.5 mm vias (this board's legal
  minimum) they connect.
* GND  B.Cu plane -> U2:2.  U2:2 is fenced on B.Cu by UART1_TX (x=164.25)
  and I2C1_SCL (x=167.09) and on F.Cu by the +3V3 trunk (x=164.41) and the
  +5V0 trunk (x=167.535).  The F.Cu GND pour in that pocket is an isolated
  island, so no zone setting can reach it: island retention, min-island-area
  and solid pad connection were all tried and none connect it.

--------------------------------------------------------------------------
THE FIVE CHANGES THAT CLOSE THEM (all reviewed and approved by the user)
--------------------------------------------------------------------------
6. +BATT NARROWING + +3V3 ROUTE.  The +BATT trunk is narrowed from 1.0 mm to
   0.6 mm over the short run beside the +3V3 cluster (7 segments).  The run is
   short so the IPC current rating is unaffected.  That opens a corridor for
   the C8:1 -> R9:1 and C8:1 -> R8:1 routes (A*-solved at 0.25 mm, 5 vias).
7. BTN_START ROUTE.  C13:1 -> U1:20 via 4 x 0.5 mm vias.  The route crosses
   to B.Cu at (143.45, 93.0), runs east, comes back to F.Cu, then steps down
   to U1:20.  A 0.6 mm via does not fit on this path; 0.5 mm (the board
   minimum) does.
8. U2:2 GND.  The +5V0 trunk gets a local F.Cu jog bulging east to x=167.90
   between y=86.94 and y=110.50, opening a 0.5 mm channel beside the U2 pad
   column.  A 0.25 mm GND trace then runs U2:2 -> down the column -> U2:7,
   which is already on the plane.
9. DANGLING VIA.  The LED_STATUS_3 via at (118.0, 81.5) was connected on
   B.Cu only and reported as via_dangling.  It carries no signal, so it is
   removed.

--------------------------------------------------------------------------
CORRECTIONS TO THE PREDECESSOR SCRIPTS (carried over from the earlier pass)
--------------------------------------------------------------------------
1. STRIP ZONE.  The B.Cu zone at uuid 1a5b2dc9-... had no net but priority 1,
   so it outranked the real GND B.Cu plane (priority 0) and owned most of the
   layer: a 2250-point sample gave it 1056 points and left the GND plane 19.
   Removing it restores the plane to 1006 and is what actually closed the two
   GND-zone unconnected items and the isolated-copper warning.  The
   predecessor removed it by slicing raw file lines 19000..21863, which starts
   three lines early (the previous zone's closing parens) and only works while
   the file keeps that exact line count; this does it by net name instead.
2. U2 VIA.  The predecessor routed U2:2 to a via sized 0.45/0.25.  Both are
   below this board's minimums (via 0.5, drill 0.3), and it sat 0.286 mm from
   I2C1_SCL where GND needs 0.30.  Its DRC filter only looked for clearance /
   shorting_items / tracks_crossing / hole_clearance, so it never saw the
   via_diameter and drill_out_of_range errors it created.
3. ROUTER CLEARANCE.  The predecessor router ran at 0.15-0.16.  This board's
   netclasses need 0.25 (Default / Signal_Critical / Power_Regulated) and 0.30
   (GND / Power_HighCurrent), so those routes could never pass DRC.

--------------------------------------------------------------------------
NOTES
--------------------------------------------------------------------------
* starved_thermal is declared "warning" in Mircomouse.kicad_pro.  A scratch
  board without that .kicad_pro beside it will report them as errors; always
  run DRC with the project file present.
* The zone fill is refreshed at the end of every pass.  A stale fill produces
  phantom zone-clearance errors, and the committed board relies on the fill
  being current.
* This script is NOT idempotent: it adds copper and removes specific items by
  coordinate.  Running it twice would duplicate the routes.  It refuses to run
  if the board already looks fixed.

Run:  python apply_all_fixes.py            # apply to hardware/Mircomouse.kicad_pcb
      python apply_all_fixes.py --check    # dry run on a copy, report DRC only
"""
import heapq
import json
import math
import os
import shutil
import subprocess
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
BOARD = os.path.join(HERE, 'Mircomouse.kicad_pcb')
PRO = os.path.join(HERE, 'Mircomouse.kicad_pro')
KCLI = r'C:\Program Files\KiCad\10.0\bin\kicad-cli.exe'

F_CU = pcbnew.F_Cu
B_CU = pcbnew.B_Cu


def V(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y))


def mm(v):
    return pcbnew.ToMM(v)


def uid(o):
    try:
        return o.m_Uuid.AsString()
    except Exception:
        return '?'


def endpoints(t):
    s, e = t.GetStart(), t.GetEnd()
    return (mm(s.x), mm(s.y)), (mm(e.x), mm(e.y))


class Ctx:
    """KiCad 10 quirk: after any board mutation board.GetTracks() degrades to a
    raw SwigPyObject that is not iterable, so snapshot everything up front."""

    def __init__(self, board):
        self.board = board
        self.tracks = [t for t in board.GetTracks()]
        self.zones = [z for z in board.Zones()]

    def track(self, layer=None, net=None, via=None):
        out = []
        for t in self.tracks:
            if via is not None and (isinstance(t, pcbnew.PCB_VIA) != via):
                continue
            if net is not None and t.GetNetname() != net:
                continue
            if layer is not None and (isinstance(t, pcbnew.PCB_VIA) or t.GetLayer() != layer):
                continue
            out.append(t)
        return out

    def remove(self, items):
        for it in items:
            self.board.Remove(it)
        return len(items)

    def seg(self, layer, net, x1, y1, x2, y2, w=0.25):
        n = self.board.FindNet(net)
        t = pcbnew.PCB_TRACK(self.board)
        t.SetStart(V(x1, y1))
        t.SetEnd(V(x2, y2))
        t.SetWidth(pcbnew.FromMM(w))
        t.SetLayer(layer)
        t.SetNet(n)
        self.board.Add(t)
        return t

    def poly(self, layer, net, pts, w=0.25):
        for i in range(len(pts) - 1):
            self.seg(layer, net, *pts[i], *pts[i + 1], w)

    def via(self, net, x, y, dia=0.6, drill=0.3):
        v = pcbnew.PCB_VIA(self.board)
        v.SetPosition(V(x, y))
        v.SetWidth(pcbnew.FromMM(dia))
        v.SetDrill(pcbnew.FromMM(drill))
        v.SetNet(self.board.FindNet(net))
        self.board.Add(v)
        return v

    def vias_at(self, net, x, y, tol=0.06):
        out = []
        for t in self.track(via=True, net=net):
            p = t.GetPosition()
            if abs(mm(p.x) - x) < tol and abs(mm(p.y) - y) < tol:
                out.append(t)
        return out


# --- 1. GND zones: drop the stray no-net zone, drop the via on J8:5, stitch C3/C5
def fix_zones(ctx):
    stray = [z for z in ctx.zones if z.GetNetname() == '']
    for z in stray:
        print(f'    removed stray no-net zone {uid(z)} on '
              f'{ctx.board.GetLayerName(z.GetLayer())}')
    ctx.remove(stray)
    n = ctx.remove(ctx.vias_at('GND', 116.0, 87.75))
    print(f'    removed {n} GND via overlapping J8:5 at (116.0,87.75)')
    ctx.via('GND', 120.0, 130.0, 0.5, 0.3)
    print('    added GND stitch via at (120.0,130.0) for the C3/C5 island')


# --- 2. U2 (MPU6050) pin 2 GND: remove the two dead F.Cu stubs
def fix_u2(ctx):
    dead = []
    for t in ctx.track(layer=F_CU, net='GND', via=False):
        (x1, y1), (x2, y2) = endpoints(t)
        if 165.7 <= x1 <= 166.0 and 92.2 <= y1 <= 93.0 and 165.7 <= x2 <= 166.0 and 92.2 <= y2 <= 93.0:
            dead.append(t)      # stub hanging south of the pad
        elif 168.0 <= x1 <= 169.0 and 98.0 <= y1 <= 99.0 and 168.0 <= x2 <= 169.0 and 98.0 <= y2 <= 99.0:
            dead.append(t)      # floating tail on the (168.75,99.0) via
    ctx.remove(dead)
    print(f'    removed {len(dead)} dead GND stub(s) around U2')


# --- 3. LED_STATUS_3: (111.0,89.5) ... (118.0,81.5)  [verified 0.25mm clean]
def fix_led3(ctx):
    f_segs = [
        (105.6, 74.2, 108.6, 74.2), (105.6, 74.2, 105.6, 89.5),
        (116.7, 73.0, 118.3, 73.0),
    ]
    b_segs = [
        (118.3, 73.0, 118.3, 81.5), (118.0, 81.5, 118.3, 81.5),
        (105.6, 89.5, 114.25, 89.5), (113.0, 73.0, 116.7, 73.0),
        (108.6, 74.2, 113.0, 74.2), (113.0, 73.0, 113.0, 74.2),
    ]
    for s in f_segs:
        ctx.seg(F_CU, 'LED_STATUS_3', *s, 0.25)
    for s in b_segs:
        ctx.seg(B_CU, 'LED_STATUS_3', *s, 0.25)
    for x, y in [(116.7, 73.0), (118.3, 73.0), (108.6, 74.2), (105.6, 89.5)]:
        ctx.via('LED_STATUS_3', x, y, 0.6, 0.3)
    print(f'    routed LED_STATUS_3: {len(f_segs)} F.Cu + {len(b_segs)} B.Cu segs, 4 vias')


# --- 4. DIP_SW2: (111.344,77.644) ... U1:22 (145.88,97.52)  [verified 0.25mm clean]
def fix_dip2(ctx):
    f_segs = [
        (108.2, 68.4, 108.2, 71.8), (108.2, 71.8, 111.6, 71.8),
        (111.4, 77.6, 111.6, 77.6), (111.344, 77.644, 111.4, 77.6),
        (111.6, 71.8, 111.6, 77.6), (105.0, 68.3, 105.0, 68.4),
        (105.0, 68.4, 108.2, 68.4), (152.2, 77.4, 152.2, 85.0),
        (152.2, 68.1, 152.2, 71.2), (152.2, 85.0, 153.5, 85.0),
        (153.5, 86.3, 154.5, 86.3), (153.5, 85.0, 153.5, 86.3),
        (154.5, 86.3, 154.5, 86.9), (146.0, 97.5, 147.5, 97.5),
        (147.5, 90.4, 147.5, 97.5), (145.88, 97.52, 146.0, 97.5),
    ]
    b_segs = [
        (152.2, 71.2, 152.2, 77.4), (147.5, 90.4, 154.5, 90.4),
        (154.5, 86.9, 154.5, 90.4), (152.2, 68.1, 153.0, 68.1),
        (153.0, 60.4, 153.0, 68.1), (153.0, 60.4, 180.7, 60.4),
        (180.7, 60.4, 180.7, 67.1), (180.7, 67.1, 188.8, 67.1),
        (188.8, 67.1, 188.8, 115.5), (182.5, 115.5, 188.8, 115.5),
        (182.5, 115.5, 182.5, 136.5), (161.6, 136.5, 182.5, 136.5),
        (161.6, 129.2, 161.6, 136.5), (103.6, 129.2, 161.6, 129.2),
        (103.6, 89.0, 103.6, 129.2), (103.6, 89.0, 105.0, 89.0),
        (105.0, 68.3, 105.0, 89.0),
    ]
    for s in f_segs:
        ctx.seg(F_CU, 'DIP_SW2', *s, 0.25)
    for s in b_segs:
        ctx.seg(B_CU, 'DIP_SW2', *s, 0.25)
    for x, y in [(147.5, 90.4), (105.0, 68.3), (154.5, 86.9), (152.2, 68.1),
                 (152.2, 77.4), (152.2, 71.2)]:
        ctx.via('DIP_SW2', x, y, 0.6, 0.3)
    print(f'    routed DIP_SW2: {len(f_segs)} F.Cu + {len(b_segs)} B.Cu segs, 6 vias')


# --- 5. +3V3: tie the regulator cluster to the B.Cu +3V3 bus under the MCU
def fix_v3_bus(ctx):
    f_segs = [
        (123.7, 79.8, 123.7, 82.0), (139.0, 99.5, 140.8, 99.5),
        (132.8, 104.9, 139.0, 104.9), (126.2, 82.0, 126.2, 84.2),
        (140.8, 99.5, 140.8932, 99.4664), (139.0, 99.5, 139.0, 104.9),
        (123.7, 82.0, 126.2, 82.0), (126.2, 98.4, 128.7, 98.4),
    ]
    b_segs = [
        (123.7, 79.8, 141.7, 79.8), (126.2, 84.2, 126.2, 98.4),
        (128.7, 98.4, 129.5, 98.4), (141.7, 69.0, 141.7, 79.8),
        (141.7, 69.0, 145.88, 69.0), (129.5, 98.4, 129.5, 103.6),
        (129.5, 103.6, 132.8, 103.6), (132.8, 103.6, 132.8, 104.9),
    ]
    for s in f_segs:
        ctx.seg(F_CU, '+3V3', *s, 0.25)
    for s in b_segs:
        ctx.seg(B_CU, '+3V3', *s, 0.25)
    for x, y in [(126.2, 98.4), (128.7, 98.4), (123.7, 79.8), (126.2, 84.2),
                 (132.8, 104.9)]:
        ctx.via('+3V3', x, y, 0.6, 0.3)
    print(f'    tied +3V3 regulator cluster to the B.Cu bus: '
          f'{len(f_segs)} F.Cu + {len(b_segs)} B.Cu segs, 5 vias')


# --- 6. +BATT narrowing + the two +3V3 cluster routes ------------------------
BATT_NARROW_BOX = (136.0, 88.0, 141.0, 100.5)     # (x0, y0, x1, y1), by segment midpoint

# The cluster route is solved with A* rather than hard-coded: the corridor is
# only ~0.3 mm wide in places, so the 0.05 mm staircase the search returns is
# load-bearing and hand-simplifying it silently cuts through DIP_SW1/DIP_SW3.
CLUSTER_WINDOW = (132.0, 85.0, 150.0, 103.0)
GRID_STEP = 0.05
CLUSTER_VIA_DIA = 0.6         # the +3V3 corridor fits a 0.6 mm via
BTN_VIA_DIA = 0.5             # the BTN_START corridor only fits the 0.5 mm minimum
VIA_COST = 6.0                # in mm-equivalents, discourages needless layer hops

# netclass clearance, from Mircomouse.kicad_pro
NET_CLEAR = {'GND': 0.30, '+BATT': 0.30, '+3V3': 0.25, '+5V0': 0.25}


def _clr(net):
    return NET_CLEAR.get(net, 0.25)


def _d_seg(px, py, x1, y1, x2, y2):
    vx, vy = x2 - x1, y2 - y1
    l2 = vx * vx + vy * vy
    if l2 == 0:
        return math.hypot(px - x1, py - y1)
    u = max(0.0, min(1.0, ((px - x1) * vx + (py - y1) * vy) / l2))
    return math.hypot(x1 + u * vx - px, y1 + u * vy - py)


def _d_rect(px, py, x0, y0, x1, y1):
    return math.hypot(max(x0 - px, 0.0, px - x1), max(y0 - py, 0.0, py - y1))


class Router:
    """2-layer A* over a 0.05 mm grid, exact geometry, bucketed obstacle lookup.

    GND zones are deliberately NOT obstacles: the pour reflows around new
    copper.  Everything else (tracks, vias, pads of other nets) is inflated by
    (clearance + half width) so any cell the search accepts is DRC-legal.
    """

    BUCK = 1.0

    def __init__(self, board):
        self.b = board
        self.obs = {'F': [], 'B': []}       # (x1,y1,x2,y2,net,halfw)
        self.pads = {'F': [], 'B': []}      # (x0,y0,x1,y1,net)
        self.vias = []                      # (x,y,net,r)
        for t in board.GetTracks():
            n = t.GetNetname()
            if isinstance(t, pcbnew.PCB_VIA):
                q = t.GetPosition()
                self.vias.append((mm(q.x), mm(q.y), n, mm(t.GetFrontWidth()) / 2.0))
                continue
            L = 'F' if t.GetLayer() == F_CU else ('B' if t.GetLayer() == B_CU else None)
            if L is None:
                continue
            s, e = t.GetStart(), t.GetEnd()
            self.obs[L].append((mm(s.x), mm(s.y), mm(e.x), mm(e.y), n, mm(t.GetWidth()) / 2.0))
        for fp in board.GetFootprints():
            for p in fp.Pads():
                bb = p.GetBoundingBox()
                r = (mm(bb.GetX()), mm(bb.GetY()), mm(bb.GetRight()), mm(bb.GetBottom()),
                     p.GetNetname())
                for L, lay in (('F', F_CU), ('B', B_CU)):
                    if p.GetLayerSet().Contains(lay):
                        self.pads[L].append(r)
        self._index()

    def _index(self):
        pad = 1.4
        self.idx = {'F': {}, 'B': {}}
        for L in ('F', 'B'):
            for s in self.obs[L]:
                self._add(L, 'S', s[0], s[1], s[2], s[3], s, pad)
            for p in self.pads[L]:
                self._add(L, 'P', p[0], p[1], p[2], p[3], p, pad)
        for v in self.vias:
            self._add('F', 'V', v[0], v[1], v[0], v[1], v, pad)
            self._add('B', 'V', v[0], v[1], v[0], v[1], v, pad)

    def _add(self, L, key, x0, y0, x1, y1, payload, pad):
        for i in range(int((min(x0, x1) - pad) // self.BUCK), int((max(x0, x1) + pad) // self.BUCK) + 1):
            for j in range(int((min(y0, y1) - pad) // self.BUCK), int((max(y0, y1) + pad) // self.BUCK) + 1):
                self.idx[L].setdefault((i, j), []).append((key, payload))

    def margin(self, x, y, L, rh, target):
        """Worst clearance margin here for copper of half-width rh. <0 = illegal."""
        i = int(x // self.BUCK)
        j = int(y // self.BUCK)
        w = 1e9
        for key, p in self.idx[L].get((i, j), ()):
            if key == 'S':
                x1, y1, x2, y2, n, hw = p
                if n == target:
                    continue
                d = _d_seg(x, y, x1, y1, x2, y2) - (max(_clr(n), _clr(target)) + hw + rh)
            elif key == 'P':
                x0, y0, x1, y1, n = p
                if n == target:
                    continue
                d = _d_rect(x, y, x0, y0, x1, y1) - (max(_clr(n), _clr(target)) + rh)
            else:
                vx, vy, n, r = p
                if n == target:
                    continue
                d = math.hypot(x - vx, y - vy) - (max(_clr(n), _clr(target)) + r + rh)
            if d < w:
                w = d
        return w

    def solve(self, net, start, goal, window=CLUSTER_WINDOW, trace_hw=0.125,
              via_dia=CLUSTER_VIA_DIA):
        """start/goal = (x, y, 'F'|'B').  Returns [(layer, [pts]), ...] or None."""
        X0, Y0, X1, Y1 = window
        nx = int(round((X1 - X0) / GRID_STEP)) + 1
        ny = int(round((Y1 - Y0) / GRID_STEP)) + 1
        tok = {}
        for L in ('F', 'B'):
            m = bytearray(nx * ny)
            for j in range(ny):
                y = Y0 + j * GRID_STEP
                for i in range(nx):
                    if self.margin(X0 + i * GRID_STEP, y, L, trace_hw, net) >= 0:
                        m[j * nx + i] = 1
            tok[L] = m
        vr = via_dia / 2.0
        vset = set()
        for j in range(ny):
            for i in range(nx):
                x, y = X0 + i * GRID_STEP, Y0 + j * GRID_STEP
                if (self.margin(x, y, 'F', vr, net) >= 0
                        and self.margin(x, y, 'B', vr, net) >= 0):
                    vset.add((i, j))

        def cell(x, y):
            return int(round((x - X0) / GRID_STEP)), int(round((y - Y0) / GRID_STEP))

        def mmi(i):
            return round(X0 + i * GRID_STEP, 3)

        def mmj(j):
            return round(Y0 + j * GRID_STEP, 3)

        si, sj = cell(start[0], start[1])
        gi, gj = cell(goal[0], goal[1])
        for (i, j, L) in ((si, sj, start[2]), (gi, gj, goal[2])):
            for dj in range(-3, 4):
                for di in range(-3, 4):
                    ii, jj = i + di, j + dj
                    if 0 <= ii < nx and 0 <= jj < ny:
                        tok[L][jj * nx + ii] = 1
        if not tok[start[2]][sj * nx + si] or not tok[goal[2]][gj * nx + gi]:
            return None

        INF = float('inf')
        dist = {'F': [INF] * (nx * ny), 'B': [INF] * (nx * ny)}
        prev = {}
        pq = []
        dist[start[2]][sj * nx + si] = 0.0
        prev[(si, sj, start[2])] = None
        heapq.heappush(pq, (0.0, 0.0, si, sj, start[2]))
        found = None
        while pq:
            _, d, i, j, L = heapq.heappop(pq)
            if d > dist[L][j * nx + i]:
                continue
            if (i, j, L) == (gi, gj, goal[2]):
                found = (i, j, L)
                break
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                a, c = i + di, j + dj
                if 0 <= a < nx and 0 <= c < ny and tok[L][c * nx + a]:
                    nd = d + GRID_STEP
                    if nd < dist[L][c * nx + a]:
                        dist[L][c * nx + a] = nd
                        prev[(a, c, L)] = (i, j, L)
                        heapq.heappush(pq, (nd + math.hypot(gi - a, gj - c) * GRID_STEP,
                                            nd, a, c, L))
            if (i, j) in vset:
                o = 'B' if L == 'F' else 'F'
                nd = d + VIA_COST
                if nd < dist[o][j * nx + i]:
                    dist[o][j * nx + i] = nd
                    prev[(i, j, o)] = (i, j, L)
                    heapq.heappush(pq, (nd + math.hypot(gi - i, gj - j) * GRID_STEP,
                                        nd, i, j, o))
        if found is None:
            return None
        path = []
        n = found
        while n is not None:
            path.append(n)
            n = prev[n]
        path.reverse()
        chunks = []
        cur = [path[0]]
        for n in path[1:]:
            if n[2] == cur[-1][2]:
                cur.append(n)
            else:
                chunks.append(cur)
                cur = [n]
        chunks.append(cur)
        out = []
        for ch in chunks:
            pts = [(mmi(n[0]), mmj(n[1])) for n in ch]
            simp = [pts[0]]
            for k in range(1, len(pts) - 1):
                ax, ay = pts[k - 1]
                bx, by = pts[k]
                cx, cy = pts[k + 1]
                if abs((bx - ax) * (cy - ay) - (by - ay) * (cx - ax)) > 1e-9:
                    simp.append(pts[k])
            simp.append(pts[-1])
            out.append((ch[0][2], simp))
        return out


def fix_3v3_cluster(ctx):
    """Narrow +BATT over the cluster, then A*-route C8:1 -> R9:1 and C8:1 -> R8:1."""
    n = 0
    for t in ctx.track(layer=F_CU, net='+BATT', via=False):
        (x1, y1), (x2, y2) = endpoints(t)
        mx, my = (x1 + x2) / 2.0, (y1 + y2) / 2.0
        if (BATT_NARROW_BOX[0] <= mx <= BATT_NARROW_BOX[2]
                and BATT_NARROW_BOX[1] <= my <= BATT_NARROW_BOX[3]
                and mm(t.GetWidth()) > 0.6):
            t.SetWidth(pcbnew.FromMM(0.6))
            n += 1
    print(f'    narrowed {n} +BATT segment(s) to 0.6 mm over the +3V3 cluster')

    # The router must see the narrowed +BATT, so snapshot it into the board first.
    ctx.board.BuildConnectivity()
    router = Router(ctx.board)
    for label, goal in (('R9:1', (140.780, 91.186, 'F')), ('R8:1', (140.856, 96.215, 'F'))):
        path = router.solve('+3V3', (140.893, 99.466, 'F'), goal)
        if not path:
            print(f'    !! no legal +3V3 path to {label} — skipped')
            continue
        for idx, (L, pts) in enumerate(path):
            ctx.poly(F_CU if L == 'F' else B_CU, '+3V3', pts, 0.25)
            if idx + 1 < len(path):
                ctx.via('+3V3', pts[-1][0], pts[-1][1], CLUSTER_VIA_DIA, 0.3)
        print(f'    A*-routed +3V3 C8:1 -> {label} '
              f'({len(path)} chunk(s), {len(path) - 1} via(s))')


# --- 7. BTN_START: C13:1 -> U1:20 (4 x 0.5 mm vias) -------------------------
# Exact A*-solved geometry; a 0.6 mm via does not fit anywhere on this path,
# 0.5 mm (the board minimum) does.  Do not "tidy" the staircase below without
# re-running DRC — each 0.05 mm step is load-bearing at 0.25 mm clearance.
BTN_F1 = [(140.855, 92.964), (140.855, 93.000), (140.900, 93.000)]
BTN_B1 = [(140.900, 93.000), (143.450, 93.000)]
BTN_F2 = [(143.450, 93.000), (143.450, 94.350)]
BTN_B2 = [(143.450, 94.350), (143.450, 95.500), (143.800, 95.500), (143.800, 95.550),
          (143.900, 95.550), (143.900, 95.600), (144.000, 95.600), (144.000, 95.650),
          (144.050, 95.650), (144.050, 95.700), (144.150, 95.700), (144.150, 95.800),
          (144.200, 95.800), (144.200, 95.850), (144.250, 95.850), (144.250, 95.950),
          (144.300, 95.950), (144.300, 96.150), (144.350, 96.150), (144.350, 96.250),
          (146.800, 96.250), (146.800, 96.300), (146.950, 96.300), (146.950, 96.350),
          (147.000, 96.350), (147.000, 96.400), (147.050, 96.400), (147.050, 96.450),
          (147.100, 96.450), (147.100, 96.600), (147.150, 96.600), (147.150, 98.150),
          (147.250, 98.150)]
BTN_F3 = [(147.250, 98.150), (147.250, 98.700), (147.200, 98.700), (147.200, 98.750),
          (147.150, 98.750), (147.150, 98.800), (147.100, 98.800), (147.100, 98.850),
          (147.050, 98.850), (147.050, 98.900), (147.000, 98.900), (147.000, 98.950),
          (146.950, 98.950), (146.950, 99.000), (146.900, 99.000), (146.900, 99.050),
          (146.850, 99.050), (146.850, 99.100), (146.800, 99.100), (146.800, 99.150),
          (146.750, 99.150), (146.750, 99.200), (146.700, 99.200), (146.700, 99.250),
          (146.650, 99.250), (146.650, 99.300), (146.600, 99.300), (146.600, 99.350),
          (146.550, 99.350), (146.550, 99.400), (146.500, 99.400), (146.500, 99.450),
          (146.450, 99.450), (146.450, 99.500), (146.400, 99.500), (146.400, 99.550),
          (146.350, 99.550), (146.350, 99.600), (146.300, 99.600), (146.300, 99.650),
          (146.250, 99.650), (146.250, 99.700), (146.200, 99.700), (146.200, 99.750),
          (146.150, 99.750), (146.150, 99.800), (146.100, 99.800), (146.100, 99.850),
          (146.050, 99.850), (146.050, 99.900), (146.000, 99.900), (146.000, 99.950),
          (145.950, 99.950), (145.950, 100.000), (145.900, 100.000), (145.880, 100.060)]


def fix_btn_start(ctx):
    ctx.poly(F_CU, 'BTN_START', BTN_F1, 0.25)
    ctx.poly(B_CU, 'BTN_START', BTN_B1, 0.25)
    ctx.poly(F_CU, 'BTN_START', BTN_F2, 0.25)
    ctx.poly(B_CU, 'BTN_START', BTN_B2, 0.25)
    ctx.poly(F_CU, 'BTN_START', BTN_F3, 0.25)
    for x, y in [(140.900, 93.000), (143.450, 93.000), (143.450, 94.350), (147.250, 98.150)]:
        ctx.via('BTN_START', x, y, 0.5, 0.3)
    print('    routed BTN_START C13:1 -> U1:20 (4 x 0.5 mm vias)')


# --- 8. U2:2 GND: jog +5V0 east, then run GND down the pad column to U2:7 ---
FIVE_V_TRUNK = (167.535, 117.437, 167.535, 76.838)
FIVE_V_JOG = [(167.535, 117.437), (167.535, 110.500), (167.900, 109.935),
              (167.900, 87.500), (167.535, 86.935), (167.535, 76.838)]


def fix_u2_gnd(ctx):
    trunk = None
    for t in ctx.track(layer=F_CU, net='+5V0', via=False):
        (x1, y1), (x2, y2) = endpoints(t)
        if (abs(x1 - FIVE_V_TRUNK[0]) < 0.01 and abs(y1 - FIVE_V_TRUNK[1]) < 0.01
                and abs(x2 - FIVE_V_TRUNK[2]) < 0.01 and abs(y2 - FIVE_V_TRUNK[3]) < 0.01):
            trunk = t
            break
    if trunk is None:
        print('    !! long +5V0 trunk not found — skipped U2:2 GND fix')
        return
    ctx.remove([trunk])
    ctx.poly(F_CU, '+5V0', FIVE_V_JOG, 0.50)
    print('    +5V0 trunk re-routed with a local jog (bulge east to x=167.90)')

    ctx.poly(F_CU, 'GND', [
        (166.600, 92.340), (167.155, 92.340), (167.155, 105.040), (166.600, 105.040),
    ], 0.25)
    print('    added GND trace U2:2 -> U2:7 (0.25 mm, F.Cu)')


# --- 9. drop the dangling LED_STATUS_3 via (B.Cu-only stub) ------------------
def fix_dangling_via(ctx):
    n = ctx.remove(ctx.vias_at('LED_STATUS_3', 118.0, 81.5))
    print(f'    removed {n} dangling LED_STATUS_3 via at (118.0,81.5)')


def apply(board):
    ctx = Ctx(board)
    print('  [1] GND zones');        fix_zones(ctx)
    print('  [2] U2:2 dead stubs');  fix_u2(ctx)
    print('  [3] LED_STATUS_3');     fix_led3(ctx)
    print('  [4] DIP_SW2');          fix_dip2(ctx)
    print('  [5] +3V3 bus tie');     fix_v3_bus(ctx)
    print('  [6] +3V3 cluster');     fix_3v3_cluster(ctx)
    print('  [7] BTN_START');        fix_btn_start(ctx)
    print('  [8] U2:2 GND');         fix_u2_gnd(ctx)
    print('  [9] dangling via');     fix_dangling_via(ctx)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    return ctx


def already_fixed(board):
    """True if the board already carries this pass's fixes (guards re-runs)."""
    for t in board.GetTracks():
        if isinstance(t, pcbnew.PCB_VIA):
            continue
        if t.GetLayer() != F_CU or t.GetNetname() != '+5V0':
            continue
        (x1, y1), (x2, y2) = endpoints(t)
        if abs(x1 - 167.9) < 0.01 or abs(x2 - 167.9) < 0.01:
            return True
    return False


def drc(path, out):
    subprocess.run([KCLI, 'pcb', 'drc', '--output', out, '--format', 'json',
                    '--severity-all', path], capture_output=True)
    d = json.load(open(out, encoding='utf-8'))
    errs = [v for v in d['violations'] if v.get('severity') == 'error']
    return d, errs, d['unconnected_items']


def main():
    check = '--check' in sys.argv
    target = BOARD
    if check:
        target = os.path.join(HERE, '_apply_all_fixes_check.kicad_pcb')
        shutil.copyfile(BOARD, target)
        shutil.copyfile(PRO, os.path.join(HERE, '_apply_all_fixes_check.kicad_pro'))

    print(f'{"CHECK on copy" if check else "APPLYING to"}: {target}')
    board = pcbnew.LoadBoard(target)
    if already_fixed(board):
        print('  board already carries these fixes — nothing to do.\n'
              '  (this script adds copper; re-running it would duplicate the routes)')
        return
    apply(board)
    board.Save(target)

    d, errs, unc = drc(target, os.path.join(HERE, '_apply_all_fixes_drc.json'))
    print(f'\n=== DRC ===  errors={len(errs)}  unconnected={len(unc)}  '
          f'warnings={len(d["violations"]) - len(errs)}')
    for v in errs:
        print(f'  ERROR {v.get("type")}: {v.get("description")}')
    for u in unc:
        print('  UNCONNECTED: ' + ' <--> '.join(it['description'] for it in u['items']))

    if check:
        for f in ('_apply_all_fixes_check.kicad_pcb', '_apply_all_fixes_check.kicad_pro'):
            p = os.path.join(HERE, f)
            if os.path.exists(p):
                os.remove(p)


if __name__ == '__main__':
    main()
