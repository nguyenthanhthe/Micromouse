"""Phase 5 silkscreen placement engine.

Exact-geometry placer for one board silk layer.  Every candidate item is
converted to its real outline polygon and tested against:

  * every solder mask aperture (pad), cleared by CLEAR_PAD   (rule: >= 0.15 mm)
  * every pre-existing footprint silk graphic, cleared by CLEAR_SILK
  * every item already committed by this pass, cleared by CLEAR_SILK
  * the board outline inset by EDGE_MARGIN, plus every Edge.Cuts hole

A bounding-box prefilter keeps the exact boolean tests rare, so the search is
fast enough to nudge every label until it lands on free ink.  That is what
holds silk_over_copper, silk_overlap and silk_edge_clearance at zero without
hand-tuning individual labels.
"""
import math

import pcbnew

F_SILK = pcbnew.F_SilkS
B_SILK = pcbnew.B_SilkS

SIZE_MAIN = 1.0
TH_MAIN = 0.15
SIZE_SMALL = 0.8
TH_SMALL = 0.12

CLEAR_PAD = 0.20      # silk ink to solder mask aperture
CLEAR_SILK = 0.25     # silk ink to silk ink
EDGE_MARGIN = 0.40    # silk ink to board edge / hole edge

DOT_DIAM = 0.8        # pin 1 marker dot, outer diameter
DOT_WIDTH = 0.20

_ERR = pcbnew.FromMM(0.005)


def mm(v):
    return pcbnew.ToMM(v)


def _bbox(poly):
    b = poly.BBox()
    return (mm(b.GetX()), mm(b.GetY()), mm(b.GetRight()), mm(b.GetBottom()))


def _overlap(a, b):
    return not (a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1])


def _inflate(box, m):
    return (box[0] - m, box[1] - m, box[2] + m, box[3] + m)


def _box_gap(a, b):
    """Shortest distance between two axis-aligned boxes; 0 when they overlap."""
    dx = max(b[0] - a[2], a[0] - b[2], 0.0)
    dy = max(b[1] - a[3], a[1] - b[3], 0.0)
    return (dx * dx + dy * dy) ** 0.5


def outline_of(item, layer, clearance=0.0):
    """Exact outline polygon of a board item, in board coordinates.

    `clearance` grows the outline by that many millimetres.  The inflation is
    applied with SHAPE_POLY_SET.Inflate rather than through
    TransformShapeToPolygon's own clearance argument, because that argument is
    ignored for plain shapes (only pads honour it), which would silently leave
    footprint silk outlines un-inflated.
    """
    ps = pcbnew.SHAPE_POLY_SET()
    try:
        if item.GetClass() == "PAD":
            item.TransformShapeToPolygon(ps, layer, 0, _ERR, pcbnew.ERROR_INSIDE)
        else:
            item.TransformShapeToPolygon(ps, layer, 0, _ERR,
                                         pcbnew.ERROR_INSIDE, False)
    except Exception:
        return None
    if not ps.OutlineCount():
        return None
    if clearance > 0.0:
        ps.Inflate(pcbnew.FromMM(clearance),
                   pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, _ERR)
    return ps


def polys_intersect(a, pa, pb):
    """True when the two (poly, bbox) pairs share area."""
    if a is None or pa is None or pb is None:
        return False
    if not _overlap(pa, pb):
        return False
    r = pcbnew.SHAPE_POLY_SET()
    r.BooleanIntersection(a, pb if isinstance(pb, pcbnew.SHAPE_POLY_SET) else a)
    return r.OutlineCount() > 0 and r.Area() > 0


def _poly_overlap(a, abox, b, bbox):
    if not _overlap(abox, bbox):
        return False
    r = pcbnew.SHAPE_POLY_SET()
    r.BooleanIntersection(a, b)
    return r.OutlineCount() > 0 and r.Area() > 0


def search_ring(radii=(0.6, 1.2, 1.8, 2.4, 3.0, 3.8, 4.6, 5.6, 6.8, 8.0), spokes=12):
    pts = [(0.0, 0.0)]
    for r in radii:
        for i in range(spokes):
            a = i * 2.0 * math.pi / spokes
            pts.append((round(r * math.cos(a), 3), round(r * math.sin(a), 3)))
    return pts


SEARCH = search_ring()

# Pin legends use a shorter leash than free-standing tags: they are placed
# through an `accept` predicate that requires the label to end up nearest its own
# pad, so the search only has to find a nearby free spot on the correct side.
PIN_SEARCH = search_ring(radii=(0.4, 0.8, 1.3, 1.9, 2.6, 3.4), spokes=10)


class Blocker:
    __slots__ = ("poly", "box", "owner", "kind")

    def __init__(self, poly, box, owner, kind):
        self.poly = poly
        self.box = box
        self.owner = owner
        self.kind = kind


class SilkLayer:
    """Places silkscreen items on one layer without creating DRC violations."""

    def __init__(self, board, layer=F_SILK):
        self.board = board
        self.layer = layer
        self.blockers = []
        self.ink = []          # (poly, box, item) committed silk
        self.keepouts = []     # regions no label may be placed inside
        self.stats = {"text": 0, "line": 0, "dot": 0, "nudged": 0,
                      "dropped": 0, "rejected": 0}

        self.outline = pcbnew.SHAPE_POLY_SET()
        self.have_outline = bool(board.GetBoardPolygonOutlines(self.outline, True)) \
            and self.outline.OutlineCount() > 0
        if self.have_outline:
            self.outline.Inflate(-pcbnew.FromMM(EDGE_MARGIN),
                                 pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, _ERR)

    # ------------------------------------------------------------ blocking
    def block_pads(self, clearance=CLEAR_PAD):
        """Solder mask apertures on this side.  DRC silk_over_copper tests these.

        A pad only blocks the silkscreen when it actually has a mask aperture on
        this side, so front-only SMD pads must not constrain B.SilkS.  This has
        to be checked explicitly: TransformShapeToPolygon() returns the pad
        outline no matter which layer is asked for.
        """
        mask = pcbnew.B_Mask if self.layer == B_SILK else pcbnew.F_Mask
        for fp in self.board.GetFootprints():
            ref = fp.GetReference()
            for pad in fp.Pads():
                if not pad.IsOnLayer(mask):
                    continue
                poly = outline_of(pad, self.layer, clearance)
                if poly:
                    self.blockers.append(Blocker(poly, _bbox(poly), ref, "pad"))

    def block_footprint_silk(self, clearance=CLEAR_SILK):
        """Silk graphics already carried by the footprints themselves."""
        for fp in self.board.GetFootprints():
            ref = fp.GetReference()
            for g in fp.GraphicalItems():
                if g.GetLayer() != self.layer:
                    continue
                poly = outline_of(g, self.layer, clearance)
                if poly:
                    self.blockers.append(Blocker(poly, _bbox(poly), ref, "silk"))

    def block_edge_holes(self, clearance=EDGE_MARGIN):
        """Mounting holes are Edge.Cuts circles; keep ink clear of the cut-out."""
        for d in self.board.GetDrawings():
            if d.GetLayer() != pcbnew.Edge_Cuts:
                continue
            if d.GetShape() != pcbnew.SHAPE_T_CIRCLE:
                continue
            poly = outline_of(d, pcbnew.Edge_Cuts, clearance)
            if poly:
                self.blockers.append(Blocker(poly, _bbox(poly), None, "hole"))

    # -------------------------------------------------------------- checks
    def _inside_board(self, poly, box):
        if not self.have_outline:
            return True
        cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
        for x, y in ((box[0], box[1]), (box[2], box[1]), (box[0], box[3]),
                     (box[2], box[3]), (cx, box[1]), (cx, box[3]),
                     (box[0], cy), (box[2], cy), (cx, cy)):
            if not self.outline.Contains(pcbnew.VECTOR2I_MM(x, y)):
                return False
        return True

    def keepout(self, region, label=""):
        """Reserve a region no *later* label may be placed inside.

        `region` is either a (x1, y1, x2, y2) box or a list of (x, y) vertices.
        Used for module bodies that are drawn as board-level outlines (the buck
        converter, the 45 degree ToF headers): those outlines are committed as
        ink, so a label cannot overlap the line itself, but it could still be
        dropped in the empty middle of the module and read as part of it.

        Pass vertices rather than a box for a diagonal body -- the bounding box
        of a 45 degree outline covers a large empty square and would needlessly
        block every label around the corner.
        """
        poly = pcbnew.SHAPE_POLY_SET()
        chain = pcbnew.SHAPE_LINE_CHAIN()
        if len(region) == 4 and all(isinstance(v, (int, float)) for v in region):
            x1, y1, x2, y2 = region
            for x, y in ((x1, y1), (x2, y1), (x2, y2), (x1, y2)):
                chain.Append(pcbnew.VECTOR2I_MM(x, y))
        else:
            for x, y in region:
                chain.Append(pcbnew.VECTOR2I_MM(x, y))
        chain.SetClosed(True)
        poly.AddOutline(chain)
        self.keepouts.append((poly, _bbox(poly), label))

    def keepout_boxes(self):
        """Bounding boxes of every reserved region, for use as `avoid` hints."""
        return [kbox for _kpoly, kbox, _label in self.keepouts]

    def _inside_keepout(self, poly, box):
        for kpoly, kbox, _label in self.keepouts:
            if not _overlap(box, kbox):
                continue
            if _poly_overlap(poly, box, kpoly, kbox):
                return True
        return False

    def fits(self, poly, box, skip_owner=None, skip_kind="silk"):
        """A candidate is free when it clears every blocker and every ink item.

        skip_owner exempts that footprint's own *silk graphics* only (used when
        a label is deliberately allowed to touch its footprint outline).  Pad
        apertures are never exempt.
        """
        if not self._inside_board(poly, box):
            return False
        if self._inside_keepout(poly, box):
            return False
        for b in self.blockers:
            if b.owner == skip_owner and b.kind == skip_kind:
                continue
            if _poly_overlap(poly, box, b.poly, b.box):
                return False
        for ipoly, ibox, _item in self.ink:
            if _poly_overlap(poly, box, ipoly, ibox):
                return False
        return True

    def _commit(self, item, poly=None):
        """Add `item` to the board and record its ink.

        The recorded polygon is grown by CLEAR_SILK, so a later candidate tested
        against it is guaranteed CLEAR_SILK of separation rather than merely not
        overlapping.  The raw box is returned because callers use it for
        placement bookkeeping.
        """
        self.board.Add(item)
        if poly is None:
            poly = outline_of(item, self.layer)
        box = _bbox(poly) if poly else None
        if poly:
            grown = pcbnew.SHAPE_POLY_SET(poly)
            grown.Inflate(pcbnew.FromMM(CLEAR_SILK),
                          pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, _ERR)
            self.ink.append((grown, _bbox(grown), item))
        return box

    def rollback(self, mark):
        """Remove every silk item committed after `mark` (a len(self.ink) value)."""
        for _poly, _box, item in self.ink[mark:]:
            self.board.Remove(item)
        del self.ink[mark:]

    # ---------------------------------------------------------- primitives
    def _mk_text(self, s, x, y, angle, size, thickness, mirrored=False):
        t = pcbnew.PCB_TEXT(self.board)
        t.SetText(s)
        t.SetLayer(self.layer)
        t.SetTextSize(pcbnew.VECTOR2I_MM(size, size))
        t.SetTextThickness(pcbnew.FromMM(thickness))
        t.SetPosition(pcbnew.VECTOR2I_MM(x, y))
        t.SetTextAngleDegrees(angle)
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER)
        t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        if mirrored:
            t.SetMirrored(True)
        return t

    def measure(self, s, size, thickness, angle=0.0):
        poly = outline_of(self._mk_text(s, 0.0, 0.0, angle, size, thickness),
                          self.layer)
        if not poly:
            return 0.0, 0.0
        b = _bbox(poly)
        return b[2] - b[0], b[3] - b[1]

    def text(self, s, x, y, angle=0.0, size=SIZE_MAIN, thickness=TH_MAIN,
             search=SEARCH, skip_owner=None, mirrored=False):
        """Place `s` near (x, y), nudging until it fits. Returns bbox or None.

        SEARCH is ordered by radius, so this takes the nearest free spot to the
        requested anchor.
        """
        probe = self._mk_text(s, x, y, angle, size, thickness, mirrored)
        for dx, dy in search:
            probe.SetPosition(pcbnew.VECTOR2I_MM(x + dx, y + dy))
            poly = outline_of(probe, self.layer)
            if poly is None:
                continue
            box = _bbox(poly)
            if self.fits(poly, box, skip_owner):
                if dx or dy:
                    self.stats["nudged"] += 1
                self.stats["text"] += 1
                return self._commit(probe, poly)
        self.stats["dropped"] += 1
        return None

    def probe_nearest(self, s, cx, cy, anchors, angle=0.0, size=SIZE_SMALL,
                      thickness=TH_SMALL, search=SEARCH, avoid=(), accept=None):
        """Find the cheapest free placement for `s` without committing it.

        Returns (cost, x, y, angle) or None.  Cost is the squared distance from
        (cx, cy) to the label centre, plus a penalty for each entry in `avoid`
        that the label would come within 1 mm of.  Keeping this separate from
        `place_nearest` lets a caller compare several spellings of the same
        label and commit only the winner, so nothing ever has to be removed from
        the board afterwards.

        `accept(box)` is an extra predicate: a candidate is only considered if it
        returns true.  Pin legends use it to require that the label end up
        nearest the pad it names.
        """
        probe = self._mk_text(s, 0.0, 0.0, angle, size, thickness)
        best = None
        for cand in anchors:
            ax, ay = cand[0], cand[1]
            aang = cand[2] if len(cand) > 2 else angle
            probe.SetTextAngleDegrees(aang)
            for dx, dy in search:
                probe.SetPosition(pcbnew.VECTOR2I_MM(ax + dx, ay + dy))
                poly = outline_of(probe, self.layer)
                if poly is None:
                    continue
                box = _bbox(poly)
                if not self.fits(poly, box):
                    continue
                if accept is not None and not accept(box):
                    continue
                mx = (box[0] + box[2]) / 2.0
                my = (box[1] + box[3]) / 2.0
                cost = (mx - cx) ** 2 + (my - cy) ** 2
                for obox in avoid:
                    g = _box_gap(box, obox)
                    if g < 1.0:
                        cost += (1.0 - g) ** 2 * 100.0
                if best is None or cost < best[0]:
                    best = (cost, ax + dx, ay + dy, aang)
                break     # nearest free offset for this anchor is enough
        return best

    def place_nearest(self, s, cx, cy, anchors, angle=0.0, size=SIZE_SMALL,
                      thickness=TH_SMALL, search=SEARCH, skip_owner=None,
                      mirrored=False, avoid=(), accept=None):
        """Place `s` at whichever anchor puts it closest to (cx, cy).

        Plain `text()` returns the first anchor that fits, which can send a label
        to a far side of its component even when a near side was free.  This
        evaluates every anchor and keeps the closest placement, so a label never
        drifts over a neighbouring part.

        `anchors` may be a flat list of (x, y) or a list of (x, y, angle) to
        give individual anchors their own rotation.  `avoid` is a list of boxes
        that the label should keep away from; each adds a penalty to the cost so
        a label prefers the side of its own part that faces open board.  `accept`
        is an extra predicate a candidate must satisfy.
        """
        best = self.probe_nearest(s, cx, cy, anchors, angle=angle, size=size,
                                  thickness=thickness, search=search,
                                  avoid=avoid, accept=accept)
        if best is None:
            self.stats["dropped"] += 1
            self.last_cost = None
            return None
        cost, bx, by, bang = best
        self.last_cost = cost
        got = self.text(s, bx, by, angle=bang, size=size, thickness=thickness,
                        search=[(0.0, 0.0)], skip_owner=skip_owner,
                        mirrored=mirrored)
        return got

    def place_best(self, variants, cx, cy, anchors, angle=0.0, size=SIZE_SMALL,
                   thickness=TH_SMALL, avoid=(), **kw):
        """Commit whichever label spelling scores best, and nothing else.

        Each variant is probed for its cheapest free placement; the lowest cost
        wins.  This lets a compact two-line spelling beat a one-line spelling
        that would have to crowd a neighbour, without ever committing the loser
        (so no board item has to be removed afterwards).

        A variant may be a plain string, or a (string, angle) pair to give it
        its own rotation -- useful in dense columns where a 90 degree label
        occupies 1.4 mm of width instead of 6.8 mm.
        """
        best = None
        for variant in variants:
            if isinstance(variant, tuple):
                s, vang = variant
            else:
                s, vang = variant, angle
            got = self.probe_nearest(s, cx, cy, anchors, angle=vang, size=size,
                                     thickness=thickness, avoid=avoid)
            if got is None:
                continue
            if best is None or got[0] < best[0]:
                best = (got[0], s, got[1], got[2], got[3])
        if best is None:
            self.stats["dropped"] += 1
            return None
        _, s, bx, by, bang = best
        self.last_cost = best[0]
        return self.text(s, bx, by, angle=bang, size=size, thickness=thickness,
                         search=[(0.0, 0.0)], **kw)

    def line(self, x1, y1, x2, y2, width=0.12, skip_owner=None):
        seg = pcbnew.PCB_SHAPE(self.board, pcbnew.SHAPE_T_SEGMENT)
        seg.SetLayer(self.layer)
        seg.SetWidth(pcbnew.FromMM(width))
        seg.SetStart(pcbnew.VECTOR2I_MM(x1, y1))
        seg.SetEnd(pcbnew.VECTOR2I_MM(x2, y2))
        poly = outline_of(seg, self.layer)
        if poly is None:
            self.stats["rejected"] += 1
            return None
        if not self.fits(poly, _bbox(poly), skip_owner):
            self.stats["rejected"] += 1
            return None
        self.stats["line"] += 1
        return self._commit(seg, poly)

    def dot(self, cx, cy, skip_owner=None, search=SEARCH):
        """Filled pin-1 marker; radius set so the drawn dot is DOT_DIAM across."""
        r = (DOT_DIAM - DOT_WIDTH) / 2.0
        for dx, dy in search:
            c = pcbnew.PCB_SHAPE(self.board, pcbnew.SHAPE_T_CIRCLE)
            c.SetLayer(self.layer)
            c.SetWidth(pcbnew.FromMM(DOT_WIDTH))
            c.SetFilled(True)
            c.SetCenter(pcbnew.VECTOR2I_MM(cx + dx, cy + dy))
            c.SetEnd(pcbnew.VECTOR2I_MM(cx + dx + r, cy + dy))
            poly = outline_of(c, self.layer)
            if poly is None:
                continue
            if self.fits(poly, _bbox(poly), skip_owner):
                self.stats["dot"] += 1
                return self._commit(c, poly)
        self.stats["rejected"] += 1
        return None
