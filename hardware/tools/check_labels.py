"""Sanity-check generated silk labels against the footprints they annotate.

Two failure modes this catches, neither of which DRC can see:

  * a label emitted twice (e.g. a part listed in two marking tables)
  * a label nudged so far from its component that it reads as belonging to a
    neighbour -- the failure that makes a bench legend actively misleading

Usage: python.exe check_labels.py [board.kicad_pcb]
"""
import collections
import os
import sys

import pcbnew

PCB = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "Mircomouse.kicad_pcb")

# How far a label may sit from its component body centre before it is suspect.
MAX_OFFSET = 6.0
# A label that mentions a reference must not sit closer to another footprint.
MAX_STEAL = 3.0


def mm(v):
    return pcbnew.ToMM(v)


def box_of(item):
    b = item.GetBoundingBox()
    return (mm(b.GetX()), mm(b.GetY()), mm(b.GetRight()), mm(b.GetBottom()))


def gap(a, b):
    dx = max(b[0] - a[2], a[0] - b[2], 0.0)
    dy = max(b[1] - a[3], a[1] - b[3], 0.0)
    return (dx * dx + dy * dy) ** 0.5


def main():
    board = pcbnew.LoadBoard(PCB)

    fps = {f.GetReference(): f for f in board.GetFootprints()}
    fp_boxes = {r: box_of(f) for r, f in fps.items()}
    pad_boxes = {}
    for ref, f in fps.items():
        for p in f.Pads():
            pad_boxes.setdefault(ref, {})[p.GetNumber()] = box_of(p)

    texts = []
    for d in board.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() in (pcbnew.F_SilkS,
                                                           pcbnew.B_SilkS):
            texts.append((d.GetText(), d.GetLayer(), box_of(d)))

    # --- duplicate detection ------------------------------------------------
    # Only component tags (a label that starts with a reference designator) are
    # expected to be unique.  Pin legends like "1:VCC" or "2:GND" legitimately
    # repeat once per connector, which is exactly what section 5.4 asks for.
    import re
    owner_re = re.compile(r"^([A-Z]{1,3}\d{1,2})\b")
    tag_counts = collections.Counter((t, l) for t, l, _ in texts
                                     if owner_re.match(t))
    dupes = [(t, l, n) for (t, l), n in tag_counts.items() if n > 1]

    # --- displacement detection --------------------------------------------
    # Map each text to the nearest footprint that it plausibly annotates: either
    # it names the reference, or it starts with "<ref> " / "<ref>:".
    far = []
    stolen = []
    for txt, layer, tbox in texts:
        m = owner_re.match(txt)
        if not m:
            continue
        ref = m.group(1)
        if ref not in fp_boxes:
            continue
        own = gap(tbox, fp_boxes[ref])
        if own > MAX_OFFSET:
            far.append((ref, txt, own))
        # nearest other footprint
        best = None
        for other, obox in fp_boxes.items():
            if other == ref:
                continue
            g = gap(tbox, obox)
            if best is None or g < best[1]:
                best = (other, g)
        if best and best[1] + MAX_STEAL < own:
            stolen.append((ref, txt, own, best[0], best[1]))

    # --- pin-legend attribution --------------------------------------------
    # A connector pin legend ("5:SCL", "PA15") carries no reference designator,
    # so the regex above cannot attribute it.  Attribute each one to its nearest
    # footprint and report legends that ended up nearer a part they cannot
    # belong to -- that is how a bare "PA15" ended up printed beside U1 pad 1.
    pin_re = re.compile(r"^\d{1,2}:|^(PA|PB|PC)\d{1,2}$")
    orphan = []
    for txt, layer, tbox in texts:
        if not pin_re.match(txt):
            continue
        ranked = sorted(((gap(tbox, b), r) for r, b in fp_boxes.items()))
        if len(ranked) < 2:
            continue
        (g0, r0), (g1, r1) = ranked[0], ranked[1]
        if g0 > MAX_OFFSET:
            orphan.append((txt, r0, g0))
        elif g1 + MAX_STEAL < g0:
            orphan.append((txt, r1, g1, r0, g0))

    # --- pin legend adjacency ----------------------------------------------
    # A legend reading "4:ENC_B" must sit nearest pad 4 of its connector.  A
    # legend beside the wrong pad is as misleading at the bench as a wrong net
    # name, and no DRC rule can see it.
    pin_re2 = re.compile(r"^(\d{1,2}):(\S+)")
    mispinned = []
    for txt, layer, tbox in texts:
        m = pin_re2.match(txt)
        if not m:
            continue
        claimed = m.group(1)
        # Owner = the footprint whose pad <claimed> is closest to this label.
        cands = []
        for ref, pads in pad_boxes.items():
            if claimed in pads:
                cands.append((gap(tbox, pads[claimed]), ref))
        if not cands:
            continue
        owner_gap, owner = min(cands)
        if owner_gap > MAX_OFFSET:
            continue
        pads = pad_boxes[owner]
        dists = {n: gap(tbox, b) for n, b in pads.items()}
        nearest = min(dists, key=lambda n: dists[n])
        if nearest != claimed and dists[claimed] > dists[nearest] + 2.0:
            mispinned.append((txt, owner, claimed, nearest,
                              dists[claimed], dists[nearest]))

    print("silk text items: %d" % len(texts))
    if dupes:
        print("\nDUPLICATE LABELS (%d):" % len(dupes))
        for t, l, n in sorted(dupes):
            print("  x%d  '%s' on %s" % (n, t, board.GetLayerName(l)))
    else:
        print("\nduplicate labels: none")

    if far:
        print("\nLABELS FAR FROM THEIR COMPONENT (> %.1f mm):" % MAX_OFFSET)
        for ref, txt, g in sorted(far, key=lambda x: -x[2]):
            print("  %-6s '%s' is %.2f mm away" % (ref, txt, g))
    else:
        print("\nlabels far from component: none")

    if stolen:
        print("\nLABELS CLOSER TO A DIFFERENT COMPONENT:")
        for ref, txt, own, other, g in stolen:
            print("  '%s' (for %s, %.2f mm) sits %.2f mm from %s"
                  % (txt, ref, own, g, other))
    else:
        print("labels closer to a neighbour: none")

    if mispinned:
        print("\nPIN LEGENDS NOT BESIDE THE PAD THEY NAME:")
        for txt, owner, claimed, nearest, own_gap, near_gap in mispinned:
            print("  %-14r names pad %s of %s but pad %s is nearer "
                  "(%.2f mm vs %.2f mm)"
                  % (txt, claimed, owner, nearest, near_gap, own_gap))
    else:
        print("pin legends: every one is beside the pad it names")

    if orphan:
        print("\nPIN LEGENDS NOT ATTRIBUTABLE TO THEIR OWNER:")
        for row in orphan:
            if len(row) == 3:
                txt, ref, g = row
                print("  '%s' is %.2f mm from its nearest footprint (%s)"
                      % (txt, g, ref))
            else:
                txt, ref, g, other, g2 = row
                print("  '%s' sits %.2f mm from %s but %.2f mm from %s"
                      % (txt, g, ref, g2, other))

    return 1 if (dupes or far or stolen or orphan or mispinned) else 0


if __name__ == "__main__":
    sys.exit(main())
