"""Read-only board inspector: dumps footprint, pad, courtyard and silkscreen geometry.

Usage: python.exe inspect_board.py [pcb_path]
Writes a full dump next to the board and prints a compact summary.
"""
import sys
import pcbnew

PCB = sys.argv[1] if len(sys.argv) > 1 else r"D:\Project\Mircomouse\hardware\Mircomouse.kicad_pcb"
OUT = PCB + ".dump.txt"


def mm(v):
    return round(pcbnew.ToMM(v), 4)


ATTR = {}
for n in ("PAD_ATTRIB_PTH", "PAD_ATTRIB_SMD", "PAD_ATTRIB_CONN", "PAD_ATTRIB_NPTH"):
    if hasattr(pcbnew, n):
        ATTR[getattr(pcbnew, n)] = n
SHAPE = {}
for n in ("PAD_SHAPE_CIRCLE", "PAD_SHAPE_RECT", "PAD_SHAPE_OVAL",
          "PAD_SHAPE_ROUNDRECT", "PAD_SHAPE_TRAPEZOID", "PAD_SHAPE_CUSTOM"):
    if hasattr(pcbnew, n):
        SHAPE[getattr(pcbnew, n)] = n

b = pcbnew.LoadBoard(PCB)
buf = []


def show(s=""):
    buf.append(s)
    print(s)


bb = b.GetBoardEdgesBoundingBox()
show("=== BOARD ===")
show("edge bbox: x=%.4f y=%.4f right=%.4f bottom=%.4f w=%.4f h=%.4f" % (
    mm(bb.GetX()), mm(bb.GetY()), mm(bb.GetRight()), mm(bb.GetBottom()),
    mm(bb.GetWidth()), mm(bb.GetHeight())))
show("footprints=%d tracks=%d zones=%d drawings=%d nets=%d" % (
    len(b.GetFootprints()), len(b.GetTracks()), b.GetAreaCount(),
    len(b.GetDrawings()), len(b.GetNetInfo().NetsByNetcode())))

show("\n=== EDGE CUTS ===")
for d in b.GetDrawings():
    if d.GetLayer() != pcbnew.Edge_Cuts:
        continue
    try:
        s, e = d.GetStart(), d.GetEnd()
        show("  %-14s (%9.4f,%9.4f) -> (%9.4f,%9.4f)" % (
            d.GetClass(), mm(s.x), mm(s.y), mm(e.x), mm(e.y)))
    except Exception:
        show("  %s" % d.GetClass())

show("\n=== FOOTPRINTS (sorted by ref) ===")
for fp in sorted(b.GetFootprints(), key=lambda f: f.GetReference()):
    pos = fp.GetPosition()
    show("\n--- %s  %s  rot=%.1f layer=%s" % (
        fp.GetReference(), fp.GetFPID().GetLibItemName(),
        fp.GetOrientationDegrees(), b.GetLayerName(fp.GetLayer())))
    show("    origin=(%.4f,%.4f)" % (mm(pos.x), mm(pos.y)))
    fbb = fp.GetBoundingBox(False, False)
    show("    fp bbox=(%.3f,%.3f)-(%.3f,%.3f)" % (
        mm(fbb.GetX()), mm(fbb.GetY()), mm(fbb.GetRight()), mm(fbb.GetBottom())))
    for lay, nm in ((pcbnew.F_CrtYd, "F.CrtYd"), (pcbnew.B_CrtYd, "B.CrtYd")):
        try:
            cy = fp.GetCourtyard(lay)
            if cy and cy.OutlineCount():
                cbb = cy.BBox()
                show("    %s bbox=(%.3f,%.3f)-(%.3f,%.3f)" % (
                    nm, mm(cbb.GetX()), mm(cbb.GetY()),
                    mm(cbb.GetRight()), mm(cbb.GetBottom())))
        except Exception as ex:
            show("    %s err %s" % (nm, ex))
    for nm, f in (("REF", fp.Reference()), ("VAL", fp.Value())):
        if f is None:
            continue
        p = f.GetPosition()
        show("    field %s '%s' vis=%s layer=%s pos=(%.3f,%.3f) h=%.2f w=%.2f th=%.2f rot=%.1f" % (
            nm, f.GetText(), f.IsVisible(), b.GetLayerName(f.GetLayer()),
            mm(p.x), mm(p.y), mm(f.GetTextHeight()), mm(f.GetTextWidth()),
            mm(f.GetTextThickness()), f.GetTextAngleDegrees()))
    for pad in fp.Pads():
        p = pad.GetPosition()
        sz = pad.GetSize()
        dr = pad.GetDrillSize()
        show("    pad %-4s net=%-24s pos=(%9.4f,%9.4f) size=(%.3f,%.3f) %s %s drill=(%.2f,%.2f) rot=%.1f" % (
            pad.GetNumber(), pad.GetNetname(), mm(p.x), mm(p.y),
            mm(sz.x), mm(sz.y), SHAPE.get(pad.GetShape(), pad.GetShape()),
            ATTR.get(pad.GetAttribute(), pad.GetAttribute()),
            mm(dr.x), mm(dr.y), pad.GetOrientationDegrees()))
    for it in fp.GraphicalItems():
        try:
            ibb = it.GetBoundingBox()
            desc = ""
            if it.GetClass() == "PCB_SHAPE":
                desc = " shape=%s w=%.3f" % (it.GetShape(), mm(it.GetWidth()))
            elif it.GetClass() == "PCB_TEXT":
                desc = " text='%s' h=%.2f th=%.2f" % (
                    it.GetText(), mm(it.GetTextHeight()), mm(it.GetTextThickness()))
            show("    gfx %-10s %-12s bbox=(%.3f,%.3f)-(%.3f,%.3f)%s" % (
                it.GetClass(), b.GetLayerName(it.GetLayer()),
                mm(ibb.GetX()), mm(ibb.GetY()), mm(ibb.GetRight()), mm(ibb.GetBottom()), desc))
        except Exception as ex:
            show("    gfx err %s" % ex)

with open(OUT, "w", encoding="utf-8") as fh:
    fh.write("\n".join(buf) + "\n")
print("\nFull dump written to %s" % OUT)
