"""Repair silkscreen in the local footprint library so no ink crosses a pad.

Two footprints shipped with silk artwork that overlaps their own solder mask
apertures, which DRC reports as `silk_over_copper`:

  LED_0805_2012Metric_Mircomouse
      three fp_line body bars drawn at y = +-0.6 and x = -1.0 run straight
      across both pads (pads span y = +-0.7).  The outline rectangle and the
      filled cathode dot already carry the polarity information, so the bars go.

  Buck_Module_17.5x12mm_Mircomouse
      the 17.5 x 12 mm body rectangle has its vertical edges at x = +-8.75,
      which is inside the pad x span (-10.15 .. -6.35), and the six polarity
      ticks sit on top of the pads.  Replaced by a body outline whose vertical
      edges are drawn only in the gap between the pad rows.

Both files are rewritten through the pcbnew API, not by text editing.
"""
import os
import sys

import pcbnew

HW_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = os.path.join(HW_DIR, "Mircomouse.pretty")


def io():
    return pcbnew.PCB_IO_KICAD_SEXPR()


def load(name):
    fp = io().FootprintLoad(LIB, name)
    if fp is None:
        raise SystemExit("could not load %s from %s" % (name, LIB))
    return fp


def silk_shapes(fp, layer=pcbnew.F_SilkS):
    return [g for g in fp.GraphicalItems() if g.GetLayer() == layer]


def add_line(fp, x1, y1, x2, y2, width=0.12, layer=pcbnew.F_SilkS):
    s = pcbnew.PCB_SHAPE(fp)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetLayer(layer)
    s.SetWidth(pcbnew.FromMM(width))
    s.SetStart(pcbnew.VECTOR2I_MM(x1, y1))
    s.SetEnd(pcbnew.VECTOR2I_MM(x2, y2))
    fp.Add(s)
    return s


def save(fp, name):
    io().FootprintSave(LIB, fp)
    print("  wrote %s.kicad_mod" % name)


def fix_led():
    name = "LED_0805_2012Metric_Mircomouse"
    print("%s:" % name)
    fp = load(name)
    removed = 0
    for g in silk_shapes(fp):
        if g.GetShape() == pcbnew.SHAPE_T_SEGMENT:
            fp.Remove(g)
            removed += 1
    print("  removed %d body bars crossing the pads" % removed)
    save(fp, name)


def fix_buck():
    name = "Buck_Module_17.5x12mm_Mircomouse"
    print("%s:" % name)
    fp = load(name)
    removed = 0
    for g in silk_shapes(fp):
        fp.Remove(g)
        removed += 1
    print("  removed %d overlapping silk items" % removed)

    # Body outline: full-width horizontal rails clear of the pad rows, plus
    # short vertical edges confined to the gap between pad 1/2 and pad 3/4.
    body_x = 8.75
    rail_y = 6.0
    gap_y = 3.2
    add_line(fp, -body_x, -rail_y, body_x, -rail_y)
    add_line(fp, -body_x, rail_y, body_x, rail_y)
    add_line(fp, -body_x, -gap_y, -body_x, gap_y)
    add_line(fp, body_x, -gap_y, body_x, gap_y)
    save(fp, name)


def main():
    print("library: %s" % LIB)
    fix_led()
    fix_buck()
    print("done")


if __name__ == "__main__":
    main()
