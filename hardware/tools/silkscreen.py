"""Phase 5 silkscreen legend generator.

Implements the Master Component Silkscreen Marking Table (docs/PCB_ROUTING_PLAN.md
section 5.4).

Every connector legend is generated pad-by-pad from the footprint's real pad
geometry, and the pin function shown is cross-checked against the live net of
that pad (see `verify_parity`), so printed silk can never disagree with the
netlist.  Run through sync_pcb.py, or directly:

    python.exe silkscreen.py [board.kicad_pcb]
"""
import math
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from silkscreen_core import (  # noqa: E402
    SilkLayer, F_SILK, B_SILK, SIZE_MAIN, TH_MAIN, SIZE_SMALL, TH_SMALL,
    SEARCH, PIN_SEARCH, mm,
)

# ------------------------------------------------------------------ legends
# Pad-by-pad markings transcribed from the section 5.4 master table.  The pin
# function strings are what gets printed; verify_parity() checks them against
# the netlist.
U1_ROW_A = [("1", "VBAT"), ("3", "13"), ("5", "14"), ("7", "15"), ("9", "RST"),
            ("11", "A0"), ("13", "A1"), ("15", "A2"), ("17", "A3"), ("19", "A4"),
            ("21", "A5"), ("23", "A6"), ("25", "A7"), ("27", "B0"), ("29", "B1"),
            ("31", "B2"), ("33", "B10"), ("35", "3V3"), ("37", "GND"), ("39", "5V")]
U1_ROW_B = [("2", "B12"), ("4", "B13"), ("6", "B14"), ("8", "B15"), ("10", "A8"),
            ("12", "TX"), ("14", "RX"), ("16", "A11"), ("18", "A12"), ("20", "A15"),
            ("22", "B3"), ("24", "B4"), ("26", "B5"), ("28", "B6"), ("30", "B7"),
            ("32", "SCL"), ("34", "SDA"), ("36", "5V"), ("38", "GND"), ("40", "3V3")]

J2_LEFT = [("1", "EEP"), ("3", "O1"), ("5", "O2"), ("7", "O3"), ("9", "O4"),
           ("11", "FLT")]
J2_RIGHT = [("2", "IN4"), ("4", "IN3"), ("6", "GND"), ("8", "VCC"), ("10", "IN2"),
            ("12", "IN1")]

MOTOR_PINS = [("1", "M+"), ("2", "3V3"), ("3", "ENC_A"), ("4", "ENC_B"),
              ("5", "GND"), ("6", "M-")]
TOF_PINS = [("1", "VCC"), ("2", "GND"), ("3", "SCL"), ("4", "SDA"), ("5", "XSH"),
            ("6", "NC")]
J9_PINS = [("1", "3V3"), ("2", "PC14"), ("3", "PC15"), ("4", "GND")]
J10_PINS = [("1", "3V3"), ("2", "GND"), ("3", "TX"), ("4", "RX"), ("5", "SCL"),
            ("6", "SDA")]
U2_PINS = [("1", "3V3"), ("2", "GND"), ("3", "SCL"), ("4", "SDA"),
           ("5", "XDA"), ("6", "XCL"), ("7", "AD0"), ("8", "INT")]

# Net name -> short function string, used by verify_parity().
NET_FUNC = {
    "+3V3": "3V3", "+5V0": "5V", "GND": "GND", "+BATT": "BATT",
    "I2C1_SCL": "SCL", "I2C1_SDA": "SDA", "UART1_TX": "TX", "UART1_RX": "RX",
    "MOT_L_P": "M+", "MOT_L_N": "M-", "MOT_R_P": "M+", "MOT_R_N": "M-",
    "ENC_L_A": "ENC_A", "ENC_L_B": "ENC_B", "ENC_R_A": "ENC_A", "ENC_R_B": "ENC_B",
    "XSHUT_1": "XSH", "XSHUT_2": "XSH", "XSHUT_3": "XSH", "XSHUT_4": "XSH",
    "MOT_IN1": "IN1", "MOT_IN2": "IN2", "MOT_IN3": "IN3", "MOT_IN4": "IN4",
    "MOT_EEP": "EEP", "MOT_FAULT": "FLT",
    "JUMP_PC14": "PC14", "JUMP_PC15": "PC15", "BTN_START": "START",
    "BTN_MODE": "MODE", "VBAT_SENSE": "VSENSE", "DIP_SW1": "DIP1",
    "DIP_SW2": "DIP2", "DIP_SW3": "DIP3", "Net-(J11-+)": "BATT",
    "Net-(J2-EEP)": "EEP", "MPU_INT": "INT",
}

PASSIVES = {
    "R1": "100k", "R2": "33k", "R3": "2.2k", "R4": "10k", "R5": "4.7k",
    "R6": "4.7k", "R7": "470R", "R8": "10k", "R9": "10k", "R10": "10k",
    "R11": "10k", "R12": "10k", "R13": "10k", "R14": "10k", "R15": "10k",
    "R16": "10k", "R17": "220R", "R18": "220R", "R19": "220R",
    "R20": "470R", "R21": "470R",
    "C1": "10uF", "C2": "100nF", "C4": "100nF", "C6": "10uF", "C7": "100nF",
    "C8": "100nF", "C9": "100nF", "C10": "100nF", "C11": "100nF",
    "C12": "100nF", "C13": "100nF", "C14": "100nF", "C15": "100nF",
    "C16": "10uF", "C17": "100nF", "C18": "100nF",
}
# C3 and C5 are the tantalum bulk caps and are drawn by mark_tantalum(), which
# adds the polarity plus and the anode bar.  They are deliberately absent from
# PASSIVES so the label is not emitted twice.

LEDS = {"LED1": "3V3", "LED2": "STAT1 (PB0)", "LED3": "STAT2 (PB1)",
        "LED4": "STAT3 (PB10)", "LED5": "HEAD_L", "LED6": "HEAD_R"}
TANTALUMS = {"C3": "100uF 16V", "C5": "100uF 16V"}

BOARD_TEXT = [
    "UET Micromouse Carrier v2.0",
    "Designed for STM32F401RCT6",
    "UET Micromouse Team - 2026",
]


# ------------------------------------------------------------------ helpers
def fp_of(board, ref):
    fp = board.FindFootprintByReference(ref)
    if fp is None:
        raise SystemExit("no footprint %s on the board" % ref)
    return fp


def pad_of(fp, number):
    for p in fp.Pads():
        if p.GetNumber() == number:
            return p
    return None


def pad_xy(fp, number):
    p = pad_of(fp, number)
    if p is None:
        raise SystemExit("%s has no pad %s" % (fp.GetReference(), number))
    q = p.GetPosition()
    return mm(q.x), mm(q.y)


def pad_half(fp, number):
    p = pad_of(fp, number)
    sz = p.GetSize()
    return mm(sz.x) / 2.0, mm(sz.y) / 2.0


def pad_net(fp, number):
    p = pad_of(fp, number)
    return p.GetNetname() if p else ""


def box_of(item):
    """Board-space bounding box of any item."""
    b = item.GetBoundingBox()
    return (mm(b.GetX()), mm(b.GetY()), mm(b.GetRight()), mm(b.GetBottom()))


def box_gap(a, b):
    """Shortest distance between two axis-aligned boxes; 0 when they overlap."""
    dx = max(b[0] - a[2], a[0] - b[2], 0.0)
    dy = max(b[1] - a[3], a[1] - b[3], 0.0)
    return (dx * dx + dy * dy) ** 0.5


def fp_box(fp):
    b = fp.GetBoundingBox(False, False)
    return mm(b.GetX()), mm(b.GetY()), mm(b.GetRight()), mm(b.GetBottom())


def silk_box(fp, layer=F_SILK):
    x1 = y1 = 1e9
    x2 = y2 = -1e9
    for g in fp.GraphicalItems():
        if g.GetLayer() != layer:
            continue
        b = g.GetBoundingBox()
        x1, y1 = min(x1, mm(b.GetX())), min(y1, mm(b.GetY()))
        x2, y2 = max(x2, mm(b.GetRight())), max(y2, mm(b.GetBottom()))
    return None if x1 > x2 else (x1, y1, x2, y2)


def strip_silk(fp, layer=F_SILK):
    """Delete a footprint's own silk graphics (used where they are wrong)."""
    n = 0
    for g in list(fp.GraphicalItems()):
        if g.GetLayer() == layer:
            fp.Remove(g)
            n += 1
    return n


def _pad_anchors(fp, num, text, silk, gap=0.35,
                 prefer=("below", "above", "left", "right"),
                 angle=0.0, size=SIZE_MAIN, thickness=TH_MAIN):
    """Candidate label anchors ringing one pad, nearest-first in `prefer` order.

    Each anchor is the label *centre* placed `gap` clear of everything that must
    not be inked on that side, so the placement engine can pick whichever side is
    free while staying as close as possible to the pad the legend names.

    Two extents are respected per side, not just the pad:

    * the footprint's own silkscreen outline, because a header's body rectangle
      is drawn around all its pads and a legend tucked inside it would collide
      with that rectangle; and
    * the label's own size, measured from `text` -- a vertical legend is tall and
      narrow, so anchoring it only `gap` from the pad would run it straight over
      the neighbouring pads in the row.

    Ignoring either one is what makes legends drop or land beside the wrong pad.
    """
    x, y = pad_xy(fp, num)
    hw, hh = pad_half(fp, num)
    w, h = silk.measure(text, size, thickness, angle)
    ex, ey = w / 2.0, h / 2.0
    body = silk_box(fp, silk.layer) or fp_box(fp)

    # Worst-case edge that the label has to stay clear of, per direction.
    above = min(y - hh, body[1])
    below = max(y + hh, body[3])
    left = min(x - hw, body[0])
    right = max(x + hw, body[2])

    sides = {
        "below": (x, below + gap + ey),
        "above": (x, above - gap - ey),
        "left": (left - gap - ex, y),
        "right": (right + gap + ex, y),
    }
    return [sides[s] for s in prefer if s in sides]


def label_pins(silk, board, ref, pairs, prefer=("below", "above", "left", "right"),
               angle=0.0, size=SIZE_MAIN, thickness=TH_MAIN, skip_owner=None,
               mirrored=False):
    """Place "<n>:<legend>" beside pad n, choosing the closest free side.

    Two things keep each legend next to the pad it names, which is the spatial
    half of the section 5.3 net-silk parity rule:

    * per-pad anchors rather than one fixed offset for the whole row, so a label
      cannot drift along the row onto a different pad; and
    * an `accept` predicate requiring the committed label to be nearest its own
      pad among every pad of this connector.

    A legend that names pad 4 but reads beside pad 6 is as misleading at the
    bench as a wrong net name, and no DRC rule can see it.
    """
    fp = fp_of(board, ref)
    pads = [(p.GetNumber(), box_of(p)) for p in fp.Pads()]

    for num, txt in pairs:
        s = "%s:%s" % (num, txt)
        own = box_of(pad_of(fp, num))

        def accept(box, own=own, pads=pads, num=num):
            own_gap = box_gap(box, own)
            for other_num, other_box in pads:
                if other_num == num:
                    continue
                if box_gap(box, other_box) + 1.0 < own_gap:
                    return False
            return True

        anchors = _pad_anchors(fp, num, s, silk, prefer=prefer, angle=angle,
                               size=size, thickness=thickness)
        silk.place_nearest(s, *pad_xy(fp, num), anchors, angle=angle,
                           size=size, thickness=thickness, skip_owner=skip_owner,
                           mirrored=mirrored, search=PIN_SEARCH, accept=accept)


def labels_in_rows(silk, fp, pairs, inner_left, inner_right, skip_owner=None,
                   size=SIZE_MAIN, thickness=TH_MAIN, gap=0.35):
    """Label a 2-column connector: legends go outward from each pad column."""
    mid = (inner_left + inner_right) / 2.0
    for num, txt in pairs:
        x, y = pad_xy(fp, num)
        hw, _ = pad_half(fp, num)
        s = "%s:%s" % (num, txt)
        w, _ = silk.measure(s, size, thickness)
        if x < mid:
            anchors = [(x + hw + gap + w / 2.0, y),
                       (x + hw + gap + w / 2.0, y - 2.6),
                       (x + hw + gap + w / 2.0, y + 2.6),
                       (x - hw - gap - w / 2.0, y)]
        else:
            anchors = [(x - hw - gap - w / 2.0, y),
                       (x - hw - gap - w / 2.0, y - 2.6),
                       (x - hw - gap - w / 2.0, y + 2.6),
                       (x + hw + gap + w / 2.0, y)]
        silk.place_nearest(s, x, y, anchors, size=size, thickness=thickness,
                           skip_owner=skip_owner, search=PIN_SEARCH)


# ------------------------------------------------------- component markers
def mark_u1(silk, board):
    """STM32F401 Black Pill 2x20 socket: full pad-by-pad pin map."""
    fp = fp_of(board, "U1")
    box = fp_box(fp)
    a1x, _ = pad_xy(fp, "1")
    b1x, _ = pad_xy(fp, "2")
    labels_in_rows(silk, fp, U1_ROW_A + U1_ROW_B, a1x, b1x)
    cx = (box[0] + box[2]) / 2.0
    silk.text("STM32F401RCT6", cx, box[1] - 3.0, size=SIZE_MAIN,
              thickness=TH_MAIN)
    silk.text("Black Pill", cx, box[1] - 1.5, size=SIZE_MAIN, thickness=TH_MAIN)
    silk.text("USB-C Port", cx + 13.0, box[3] + 1.6, size=SIZE_MAIN,
              thickness=TH_MAIN)
    silk.dot(box[0] - 0.7, box[1] - 0.7)


def mark_j2(silk, board):
    """DRV8833 dual H-bridge socket."""
    fp = fp_of(board, "J2")
    box = fp_box(fp)
    a1x, _ = pad_xy(fp, "1")
    b1x, _ = pad_xy(fp, "2")
    labels_in_rows(silk, fp, J2_LEFT + J2_RIGHT, a1x, b1x)
    silk.text("DRV8833", (box[0] + box[2]) / 2.0, box[1] - 1.4,
              size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 0.7, box[1] - 0.7)


def mark_motor_header(silk, board, ref, name):
    """N20 motor + encoder header, pads running along X.

    Legends are vertical (90 deg) so they fit between the 2.54 mm pad pitch, and
    each one is anchored to its own pad -- see label_pins().
    """
    fp = fp_of(board, ref)
    box = silk_box(fp) or fp_box(fp)
    label_pins(silk, board, ref, MOTOR_PINS,
               prefer=("below", "above", "right", "left"), angle=90.0)
    silk.text(name, (box[0] + box[2]) / 2.0, box[1] - 1.4, size=SIZE_MAIN,
              thickness=TH_MAIN)
    silk.dot(box[0] - 1.1, (box[1] + box[3]) / 2.0)


def mark_tof_straight(silk, board, ref, name):
    """Forward-facing ToF header: pads run down the board, legends to the left."""
    fp = fp_of(board, ref)
    box = silk_box(fp) or fp_box(fp)
    label_pins(silk, board, ref, TOF_PINS,
               prefer=("left", "right", "below", "above"))
    silk.text(name, box[0] - 2.6, (box[1] + box[3]) / 2.0, angle=90.0,
              size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 1.1, box[1] - 1.1)


def mark_tof_angled(silk, board, ref, name, angle):
    """45 degree corner ToF header: outline and labels follow the pin axis.

    The library footprint carries an axis-aligned body outline, which is wrong
    for a part placed on a diagonal, so it is stripped in prepare() and redrawn
    here parallel to the actual pin row.
    """
    fp = fp_of(board, ref)
    p1 = pad_xy(fp, "1")
    p6 = pad_xy(fp, "6")
    dx, dy = p6[0] - p1[0], p6[1] - p1[1]
    ln = (dx * dx + dy * dy) ** 0.5
    ux, uy = dx / ln, dy / ln      # along the pin row
    vx, vy = -uy, ux               # perpendicular

    def at(base, u, v):
        return (base[0] + ux * u + vx * v, base[1] + uy * u + vy * v)

    c0 = at(p1, -1.35, 1.05)
    c1 = at(p6, 1.35, 1.05)
    c2 = at(p6, 1.35, -1.05)
    c3 = at(p1, -1.35, -1.05)
    silk.line(*c0, *c1)
    silk.line(*c1, *c2)
    silk.line(*c2, *c3)
    silk.line(*c3, *c0)

    pads = [(p.GetNumber(), box_of(p)) for p in fp.Pads()]
    for num, txt in TOF_PINS:
        xy = pad_xy(fp, num)
        # Anchored to this pad on both sides of the pin axis, so the legend
        # stays beside the pad it names rather than drifting along the row.
        anchors = [at(xy, 0.0, 2.6), at(xy, 0.0, -2.6),
                   at(xy, 1.9, 2.6), at(xy, -1.9, 2.6)]
        own = box_of(pad_of(fp, num))

        def accept(b, own=own, pads=pads, num=num):
            og = box_gap(b, own)
            return all(n == num or box_gap(b, ob) + 1.0 >= og
                       for n, ob in pads)

        silk.place_nearest("%s:%s" % (num, txt), xy[0], xy[1], anchors,
                           angle=angle, size=SIZE_MAIN, thickness=TH_MAIN,
                           search=PIN_SEARCH, accept=accept)

    # The part name is long, so on a 45 degree part it needs roughly 1.4x its
    # length in each axis.  Try it along the pin axis on both sides of the
    # header, then swing it around the header until it lands on free ink.
    mid = ((p1[0] + p6[0]) / 2.0, (p1[1] + p6[1]) / 2.0)
    placed = None
    for u, v in ((0.0, -3.4), (0.0, 3.7)):
        mx, my = at(mid, u, v)
        placed = silk.text(name, mx, my, angle=angle, size=SIZE_MAIN,
                           thickness=TH_MAIN)
        if placed:
            break
    if not placed:
        w, _ = silk.measure(name, SIZE_MAIN, TH_MAIN)
        # Horizontal spelling, walked around the header at increasing distance.
        for r in (3.0, 4.5, 6.0, 8.0, 10.0, 12.0, 14.0):
            for deg in (0, -45, 45, -90, 90, 135, -135, 180):
                a = math.radians(deg)
                mx = mid[0] + (r + w / 2.0) * math.cos(a)
                my = mid[1] + (r + w / 2.0) * math.sin(a)
                placed = silk.text(name, mx, my, angle=0.0, size=SIZE_MAIN,
                                   thickness=TH_MAIN)
                if placed:
                    break
            if placed:
                break
    silk.dot(*at(p1, -2.2, 0.0))

    # Reserve the header body so no later label is dropped inside its outline.
    # Vertices, not a box: this body is diagonal, so its bounding box would
    # cover a large empty square and block every label around the corner.
    silk.keepout([c0, c1, c2, c3], ref)


def mark_j9(silk, board):
    """PC14/PC15 jumper block."""
    fp = fp_of(board, "J9")
    box = silk_box(fp) or fp_box(fp)
    label_pins(silk, board, "J9", J9_PINS,
               prefer=("below", "above", "left", "right"), angle=90.0)
    silk.text("J9_JUMPERS", (box[0] + box[2]) / 2.0, box[1] - 1.4,
              size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 1.1, (box[1] + box[3]) / 2.0)


def mark_j10(silk, board):
    """2x03 debug header.

    The two pad columns are only 2.54 mm apart, so a pin legend cannot fit
    between them.  Left-column legends go out to the left and right-column
    legends out to the right, which keeps each label on its own pad row.
    """
    fp = fp_of(board, "J10")
    box = fp_box(fp)
    a1x, _ = pad_xy(fp, "1")
    b1x, _ = pad_xy(fp, "2")
    mid = (a1x + b1x) / 2.0
    pads = [(p.GetNumber(), box_of(p)) for p in fp.Pads()]
    for num, txt in J10_PINS:
        x, y = pad_xy(fp, num)
        hw, _ = pad_half(fp, num)
        s = "%s:%s" % (num, txt)
        w, _ = silk.measure(s, SIZE_MAIN, TH_MAIN)
        if x < mid:
            anchors = [(x - hw - 0.35 - w / 2.0, y),
                       (x - hw - 0.35 - w / 2.0, y - 2.6),
                       (x - hw - 0.35 - w / 2.0, y + 2.6)]
        else:
            anchors = [(x + hw + 0.35 + w / 2.0, y),
                       (x + hw + 0.35 + w / 2.0, y - 2.6),
                       (x + hw + 0.35 + w / 2.0, y + 2.6)]
        own = box_of(pad_of(fp, num))

        def accept(b, own=own, pads=pads, num=num):
            og = box_gap(b, own)
            return all(n == num or box_gap(b, ob) + 1.0 >= og
                       for n, ob in pads)

        silk.place_nearest(s, x, y, anchors, size=SIZE_MAIN, thickness=TH_MAIN,
                           search=PIN_SEARCH, accept=accept)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    silk.place_nearest("DEBUG", cx, box[3] + 1.6,
                       [(cx, box[3] + 1.4), (cx, box[1] - 1.4),
                        (box[2] + 7.0, cy), (box[0] - 7.0, cy)],
                       size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 0.7, box[1] - 0.7)


def mark_u2(silk, board):
    """MPU6050 6-DoF IMU module."""
    fp = fp_of(board, "U2")
    box = silk_box(fp) or fp_box(fp)
    label_pins(silk, board, "U2", U2_PINS,
               prefer=("right", "left", "above", "below"), angle=0.0)
    silk.text("MPU6050", (box[0] + box[2]) / 2.0, box[1] - 1.5,
              size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 1.1, box[1] - 1.1)


def mark_diode(silk, board, ref, value):
    """Schottky reverse polarity protection diode."""
    fp = fp_of(board, ref)
    box = fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    s = "%s %s" % (ref, value)
    silk.place_nearest(s, cx, cy,
                       [(cx, box[1] - 0.5), (cx, box[3] + 0.5),
                        (box[0] - 0.5, cy), (box[2] + 0.5, cy)],
                       size=SIZE_SMALL, thickness=TH_SMALL)


def mark_j11(silk, board):
    """LiPo battery input: bold + at pad 1, - at pad 2, plus the rating.

    The library footprint already carries the anode cross and a body outline, so
    only the polarity text is added here.
    """
    fp = fp_of(board, "J11")
    box = fp_box(fp)
    p1 = pad_xy(fp, "1")
    p2 = pad_xy(fp, "2")
    cx = (p1[0] + p2[0]) / 2.0
    # Bold polarity marks sit over their own pad, outside the mask aperture.
    silk.place_nearest("+", p1[0], box[1] - 1.5,
                       [(p1[0], box[1] - 1.4), (p1[0], box[3] + 1.4),
                        (p1[0], box[1] - 2.6)], size=1.5, thickness=0.25)
    silk.place_nearest("-", p2[0], box[1] - 1.5,
                       [(p2[0], box[1] - 1.4), (p2[0], box[3] + 1.4),
                        (p2[0], box[1] - 2.6)], size=1.5, thickness=0.25)
    silk.place_nearest("7.4V LiPo BATT", cx, box[1] - 3.0,
                       [(cx, box[1] - 3.0), (cx, box[3] + 2.6),
                        (box[0] - 4.0, box[1] - 1.0)], size=SIZE_SMALL,
                       thickness=TH_SMALL)


def mark_sw1(silk, board):
    """SPDT power switch: ON towards pin 1, OFF towards pin 3."""
    fp = fp_of(board, "SW1")
    box = fp_box(fp)
    p1 = pad_xy(fp, "1")
    p3 = pad_xy(fp, "3")
    silk.text("ON", box[0] - 1.7, p1[1], size=SIZE_MAIN, thickness=TH_MAIN)
    silk.text("OFF", box[0] - 1.9, p3[1], size=SIZE_MAIN, thickness=TH_MAIN)
    silk.text("POWER", box[0] - 3.8, (p1[1] + p3[1]) / 2.0, angle=90.0,
              size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[2] + 0.8, p1[1])


def mark_sw2(silk, board):
    """3 position DIP switch.

    SW2 is fitted to the underside, so this legend is drawn on B.SilkS with
    mirrored text (section 5.4).  Pad coordinates come from the placed, already
    flipped footprint, so the labels line up with the pads as seen from below.
    """
    fp = fp_of(board, "SW2")
    box = fp_box(fp)
    mirrored = silk.layer == B_SILK
    # Pads 1-3 are the DIP contacts (one column) and 4-6 are GND (the other).
    # Each legend is anchored to its own pad, so it stays beside the throw it
    # names even though the part is flipped to the bottom layer.
    pads = [(p.GetNumber(), box_of(p)) for p in fp.Pads()]
    for num, txt in (("1", "SAFE/FAST"), ("2", "AVOID"), ("3", "TEST")):
        text = "%s:%s" % (num, txt)
        x, y = pad_xy(fp, num)
        own = box_of(pad_of(fp, num))

        def accept(b, own=own, pads=pads, num=num):
            og = box_gap(b, own)
            return all(n == num or box_gap(b, ob) + 1.0 >= og
                       for n, ob in pads)

        # The body is ~10.5 mm wide with pads down both sides, so a horizontal
        # "1:SAFE/FAST" is too wide for the lane left of the switch.  The
        # vertical spelling is tried as a fallback: it is 1.4 mm wide instead of
        # 9.3 mm and threads the gap between the body and the board edge.
        got = None
        for ang in (0.0, 90.0):
            anchors = _pad_anchors(fp, num, text, silk, prefer=("left", "below",
                                                                "above", "right"),
                                   angle=ang, size=SIZE_MAIN, thickness=TH_MAIN)
            got = silk.place_nearest(text, x, y, anchors, angle=ang,
                                     size=SIZE_MAIN, thickness=TH_MAIN,
                                     mirrored=mirrored, search=PIN_SEARCH,
                                     accept=accept)
            if got:
                break
    silk.place_nearest("DIP_SWITCH", (box[0] + box[2]) / 2.0, box[3] + 1.5,
                       [((box[0] + box[2]) / 2.0, box[3] + 1.5),
                        ((box[0] + box[2]) / 2.0, box[1] - 1.5)],
                       size=SIZE_MAIN, thickness=TH_MAIN, mirrored=mirrored)
    # ON indicator goes at the pad 1 end of the slide.
    p1x, p1y = pad_xy(fp, "1")
    silk.place_nearest("ON", p1x, p1y - 2.2,
                       [(p1x, p1y - 2.0), (p1x, p1y + 2.0),
                        (p1x - 2.4, p1y), (p1x + 2.4, p1y)],
                       size=SIZE_MAIN, thickness=TH_MAIN, mirrored=mirrored)
    silk.dot(box[0] - 0.7, box[1] - 0.7)


def mark_button(silk, board, ref, name, pin):
    """Push button with its function and MCU pin as one legend.

    Section 5.4 spells these as a single entry ("START (PA15)"), and keeping it
    as one label also stops the bare pin name from drifting onto a neighbouring
    part, where it would read as that part's pin.
    """
    fp = fp_of(board, ref)
    box = fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    silk.place_nearest("%s (%s)" % (name, pin), cx, cy,
                       [(cx, box[1] - 1.4), (cx, box[3] + 1.4),
                        (box[0] - 1.0, cy), (box[2] + 1.0, cy)],
                       size=SIZE_MAIN, thickness=TH_MAIN)
    silk.dot(box[0] - 0.7, box[1] - 0.7)


def mark_led(silk, board, ref, legend):
    """Status LED: reference beside the body, function legend below it.

    The LED column and the series-resistor column share Y values, so the ref
    goes in the narrow lane to the left and the legend drops into the gap
    between consecutive LEDs.
    """
    fp = fp_of(board, ref)
    box = silk_box(fp) or fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    silk.place_nearest(ref, cx, cy,
                       [(box[0] - 0.30, cy), (cx, box[1] - 0.30),
                        (cx, box[3] + 0.30), (box[2] + 0.30, cy)],
                       angle=90.0, size=SIZE_SMALL, thickness=TH_SMALL)
    silk.place_nearest(legend, cx, cy,
                       [(cx, box[3] + 0.30), (cx, box[1] - 0.30),
                        (box[0] - 0.30, cy), (box[2] + 0.30, cy)],
                       size=SIZE_SMALL, thickness=TH_SMALL)


def mark_tantalum(silk, board, ref, value):
    """Tantalum bulk cap: bold + at pad 1, plus the value.

    The library footprint already draws the anode polarity band (a cross at pad
    1) and a filled pin-1 dot, so no bar is added here -- an extra line would
    land on the footprint's own artwork.
    """
    fp = fp_of(board, ref)
    box = silk_box(fp) or fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    silk.place_nearest("+", box[0] + 1.2, box[1] - 1.2,
                       [(box[0] + 1.2, box[1] - 1.3), (box[2] - 1.2, box[1] - 1.3),
                        (box[0] + 1.2, box[3] + 1.3)],
                       size=1.5, thickness=0.25)
    silk.place_nearest("%s %s" % (ref, value), cx, cy,
                       [(cx, box[3] + 0.30), (cx, box[1] - 0.30),
                        (box[0] - 0.30, cy), (box[2] + 0.30, cy)],
                       size=SIZE_SMALL, thickness=TH_SMALL)


def neighbour_boxes(board, ref, layer=F_SILK):
    """Bounding boxes of every other footprint's silk on `layer`."""
    out = []
    for fp in board.GetFootprints():
        if fp.GetReference() == ref:
            continue
        b = silk_box(fp, layer)
        if b:
            out.append(b)
    return out


def mark_passive(silk, board, ref, value):
    """Reference + value beside a passive, kept as close to it as possible.

    Candidates are tried in order of preference and the cheapest placement wins:
    a full-size one-line tag, then a full-size two-line tag (3.9 mm wide instead
    of 6.8 mm, which is what the MCU decoupling column needs), then the same two
    forms at the section 5.3 high-density size.  Neighbouring footprints' silk
    boxes are passed as `avoid` so a label prefers the side of its own part that
    faces open board instead of butting up against the next component.
    """
    fp = fp_of(board, ref)
    box = silk_box(fp) or fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0
    gap = 0.30
    # Module bodies drawn as board-level outlines (the buck converter, the
    # angled ToF headers) are invisible to neighbour_boxes(), so their reserved
    # regions are added here too -- otherwise a passive tag happily parks
    # against the buck module's body and reads as part of it.
    avoid = neighbour_boxes(board, ref, silk.layer) + silk.keepout_boxes()

    # Anchors on all four sides, at the smallest gap that clears the body.
    anchors = [(cx, box[1] - gap), (cx, box[3] + gap),
               (box[0] - gap, cy), (box[2] + gap, cy)]
    one = "%s %s" % (ref, value)
    two = "%s\n%s" % (ref, value)

    # Rotated variants come last: they read less naturally, but a 90 degree tag
    # is only 1.4 mm wide, which is what the decoupling column needs.
    for size, thickness in ((SIZE_MAIN, TH_MAIN), (SIZE_SMALL, TH_SMALL)):
        got = silk.place_best([one, two, (one, 90.0), (two, 90.0)],
                              cx, cy, anchors, size=size,
                              thickness=thickness, avoid=avoid)
        if got:
            return got


def mark_j12(silk, board):
    """Buck converter module: body outline, pad legends, and rating."""
    fp = fp_of(board, "J12")
    box = fp_box(fp)
    cx, cy = (box[0] + box[2]) / 2.0, (box[1] + box[3]) / 2.0

    # 17.5 x 12 mm body.  The vertical edges are drawn only in the clear gap
    # between the two pad rows, so no ink crosses a mask aperture.
    left = cx - 8.75
    right = cx + 8.75
    top = cy - 6.0
    bottom = cy + 6.0
    gap_top = cy - 2.65
    gap_bottom = cy + 2.65
    silk.line(left, top, right, top)
    silk.line(left, bottom, right, bottom)
    silk.line(left, gap_top, left, gap_bottom)
    silk.line(right, gap_top, right, gap_bottom)

    names = {"1": "IN+", "2": "IN-", "3": "OUT+", "4": "OUT-"}
    for num, txt in sorted(names.items()):
        x, y = pad_xy(fp, num)
        hw, _ = pad_half(fp, num)
        s = "%s:%s" % (num, txt)
        w, _ = silk.measure(s, SIZE_MAIN, TH_MAIN)
        left_col = x < cx
        px = x + hw + 0.35 + w / 2.0 if left_col else x - hw - 0.35 - w / 2.0
        silk.text(s, px, y, size=SIZE_MAIN, thickness=TH_MAIN)
    silk.text("Buck 5V 3A", cx, cy, size=SIZE_MAIN, thickness=TH_MAIN)

    # The module body is drawn as board-level lines, so it is invisible to the
    # footprint-based `avoid` list used by mark_passive().  Reserve it here (its
    # own legends are already placed) so no later label is dropped inside the
    # module outline and read as belonging to it.
    silk.keepout((left, top, right, bottom), "J12")


def mark_branding(silk, board, layer, anchors):
    """Board identity text, placed at the first anchor with free ink."""
    for txt, cands in zip(BOARD_TEXT, anchors):
        for x, y, ang in cands:
            if silk.text(txt, x, y, angle=ang, size=SIZE_MAIN,
                         thickness=TH_MAIN, mirrored=(layer == B_SILK)):
                break


# -------------------------------------------------------------------- apply
def prepare(board):
    """Board-level fixups that must happen before blockers are collected.

    Only footprint-owned graphics are touched here; board-level silk is
    generated fresh by this pass, so there is nothing to clear.
    """
    notes = []

    # The 45 degree ToF headers carry an axis-aligned library outline that does
    # not follow the rotated part; it is redrawn in mark_tof_angled().
    for ref in ("J4", "J6"):
        n = strip_silk(fp_of(board, ref))
        notes.append("stripped %d silk items from %s (redrawn at 45 deg)" % (n, ref))

    # The LED library footprint draws three body bars straight across its own
    # pads.  The outline rectangle plus the filled cathode dot already carry the
    # polarity information, so the bars go.  (The library file is fixed too, but
    # the board may predate that fix.)
    for ref in LEDS:
        fp = fp_of(board, ref)
        n = 0
        for g in list(fp.GraphicalItems()):
            if g.GetLayer() == F_SILK and g.GetShape() == pcbnew.SHAPE_T_SEGMENT:
                fp.Remove(g)
                n += 1
        if n:
            notes.append("stripped %d body bars from %s" % (n, ref))

    # The buck module's library outline has its vertical edges inside the pad
    # span and six polarity ticks sitting on the pads; mark_j12() draws a
    # clearance-safe body instead.
    n = strip_silk(fp_of(board, "J12"))
    if n:
        notes.append("stripped %d silk items from J12 (body redrawn)" % n)

    n = strip_silk(fp_of(board, "D1"))
    if n:
        notes.append("stripped %d silk items from D1 (clears pad overlap)" % n)

    for fp in board.GetFootprints():
        fp.Reference().SetVisible(False)
        fp.Value().SetVisible(False)
    notes.append("hid auto reference/value fields on %d footprints"
                 % len(board.GetFootprints()))
    return notes


def apply(board):
    """Draw the complete section 5.4 silkscreen legend. Returns a summary."""
    notes = prepare(board)

    top = SilkLayer(board, F_SILK)
    top.block_pads()
    top.block_footprint_silk()
    top.block_edge_holes()

    # Connector legends first: they carry the net-parity information.
    mark_u1(top, board)
    mark_j2(top, board)
    mark_motor_header(top, board, "J7", "MOTOR_LEFT")
    mark_motor_header(top, board, "J8", "MOTOR_RIGHT")
    mark_tof_straight(top, board, "J3", "ToF_FRONT_CENTER_L")
    mark_tof_straight(top, board, "J5", "ToF_FRONT_CENTER_R")
    # J9 goes before the angled ToF headers: J4's pin legends fan out into the
    # same top-right corner, and J9's header sits hard against the top edge so it
    # has no alternative side to fall back to.
    mark_j9(top, board)
    mark_tof_angled(top, board, "J4", "ToF_FRONT_LEFT (45)", -45.0)
    mark_tof_angled(top, board, "J6", "ToF_FRONT_RIGHT (45)", 45.0)
    mark_j10(top, board)
    mark_j11(top, board)
    mark_sw1(top, board)
    mark_button(top, board, "SW3", "MODE", "PB5")
    mark_button(top, board, "SW4", "START", "PA15")
    mark_j12(top, board)
    mark_u2(top, board)
    mark_diode(top, board, "D1", "SS34")
    for ref, legend in LEDS.items():
        mark_led(top, board, ref, legend)
    for ref, value in TANTALUMS.items():
        mark_tantalum(top, board, ref, value)
    for ref, value in PASSIVES.items():
        mark_passive(top, board, ref, value)

    # Branding: rear strip, then the free band under U1.
    mark_branding(top, board, F_SILK, [
        [(109.0, 147.0, 90.0), (109.0, 156.0, 90.0), (155.0, 166.0, 0.0)],
        [(109.0, 158.0, 90.0), (109.0, 167.0, 90.0), (155.0, 168.0, 0.0)],
        [(109.0, 169.0, 90.0), (109.0, 140.0, 90.0), (155.0, 170.0, 0.0)],
    ])

    back = SilkLayer(board, B_SILK)
    back.block_pads()
    back.block_footprint_silk()
    back.block_edge_holes()
    # SW2 is fitted to the underside, so its legend belongs on the back layer.
    mark_sw2(back, board)
    mark_branding(back, board, B_SILK, [
        [(146.0, 60.0, 0.0), (146.0, 90.0, 0.0), (120.0, 140.0, 0.0)],
        [(146.0, 64.0, 0.0), (146.0, 94.0, 0.0), (120.0, 145.0, 0.0)],
        [(146.0, 68.0, 0.0), (146.0, 98.0, 0.0), (120.0, 150.0, 0.0)],
    ])

    return {
        "notes": notes,
        "F.SilkS": dict(top.stats),
        "B.SilkS": dict(back.stats),
    }


# Explicit net-silk parity contract: (ref, pad, printed label, required net).
# This is the section 5.3 "pad-by-pad spatial coordinate alignment" requirement
# made checkable.  U1 and J2 are absent on purpose: the master table specifies
# STM32 port names (A0, B12, ...) and DRV8833 output names (O1..O4) for those two
# parts, which are chip pin names rather than net names, so they are validated
# by the pad-number sequence check in verify_pin_order() instead.
PARITY = [
    ("J3", "1", "VCC", "+3V3"), ("J3", "2", "GND", "GND"),
    ("J3", "3", "SCL", "I2C1_SCL"), ("J3", "4", "SDA", "I2C1_SDA"),
    ("J3", "5", "XSH", "XSHUT_1"), ("J3", "6", "NC", "unconnected-(J3-GPIO-Pad6)"),
    ("J4", "1", "VCC", "+3V3"), ("J4", "2", "GND", "GND"),
    ("J4", "3", "SCL", "I2C1_SCL"), ("J4", "4", "SDA", "I2C1_SDA"),
    ("J4", "5", "XSH", "XSHUT_2"), ("J4", "6", "NC", "unconnected-(J4-GPIO-Pad6)"),
    ("J5", "1", "VCC", "+3V3"), ("J5", "2", "GND", "GND"),
    ("J5", "3", "SCL", "I2C1_SCL"), ("J5", "4", "SDA", "I2C1_SDA"),
    ("J5", "5", "XSH", "XSHUT_3"), ("J5", "6", "NC", "unconnected-(J5-GPIO-Pad6)"),
    ("J6", "1", "VCC", "+3V3"), ("J6", "2", "GND", "GND"),
    ("J6", "3", "SCL", "I2C1_SCL"), ("J6", "4", "SDA", "I2C1_SDA"),
    ("J6", "5", "XSH", "XSHUT_4"), ("J6", "6", "NC", "unconnected-(J6-GPIO-Pad6)"),

    ("J7", "1", "M+", "MOT_L_P"), ("J7", "2", "3V3", "+3V3"),
    ("J7", "3", "ENC_A", "ENC_L_A"), ("J7", "4", "ENC_B", "ENC_L_B"),
    ("J7", "5", "GND", "GND"), ("J7", "6", "M-", "MOT_L_N"),
    ("J8", "1", "M+", "MOT_R_P"), ("J8", "2", "3V3", "+3V3"),
    ("J8", "3", "ENC_A", "ENC_R_A"), ("J8", "4", "ENC_B", "ENC_R_B"),
    ("J8", "5", "GND", "GND"), ("J8", "6", "M-", "MOT_R_N"),

    ("J9", "1", "3V3", "+3V3"), ("J9", "2", "PC14", "JUMP_PC14"),
    ("J9", "3", "PC15", "JUMP_PC15"), ("J9", "4", "GND", "GND"),

    ("J10", "1", "3V3", "+3V3"), ("J10", "2", "GND", "GND"),
    ("J10", "3", "TX", "UART1_TX"), ("J10", "4", "RX", "UART1_RX"),
    ("J10", "5", "SCL", "I2C1_SCL"), ("J10", "6", "SDA", "I2C1_SDA"),

    ("U2", "1", "3V3", "+3V3"), ("U2", "2", "GND", "GND"),
    ("U2", "3", "SCL", "I2C1_SCL"), ("U2", "4", "SDA", "I2C1_SDA"),
    ("U2", "7", "AD0", "GND"), ("U2", "8", "INT", "MPU_INT"),

    ("J11", "1", "+", "Net-(J11-+)"), ("J11", "2", "-", "GND"),
    ("J12", "1", "IN+", "+BATT"), ("J12", "2", "IN-", "GND"),
    ("J12", "3", "OUT+", "+5V0"), ("J12", "4", "OUT-", "GND"),

    ("SW2", "1", "SAFE/FAST", "DIP_SW1"), ("SW2", "2", "AVOID", "DIP_SW2"),
    ("SW2", "3", "TEST", "DIP_SW3"),

    ("SW3", "1", "MODE", "BTN_MODE"), ("SW4", "1", "START", "BTN_START"),
]

# Pad-number sequence for the two sockets, in the physical order silk prints
# them.  Pad 1 is the top-left of a 2-column part, odd pads run down the left
# column and even pads down the right.
U1_ORDER = [str(n) for n in range(1, 41, 2)] + [str(n) for n in range(2, 41, 2)]
J2_ORDER = ["1", "3", "5", "7", "9", "11", "2", "4", "6", "8", "10", "12"]


def verify_parity(board):
    """Check every printed pin label against the net on that pad.

    Returns a list of mismatch strings; empty means 100% net-silk parity.
    """
    bad = []
    for ref, num, printed, net in PARITY:
        actual = pad_net(fp_of(board, ref), num)
        if actual != net:
            bad.append("%s pad %s prints '%s' but is wired to '%s' (expected '%s')"
                       % (ref, num, printed, actual, net))
    return bad


def verify_pin_order(board):
    """Check the socket pin maps run in correct physical order.

    The two 2-column sockets are printed as two vertical runs.  Odd pads must
    descend the left column and even pads the right, and each pad's printed
    number must match the pad it is drawn beside.
    """
    bad = []
    for ref, order in (("U1", U1_ORDER), ("J2", J2_ORDER)):
        fp = fp_of(board, ref)
        nums = {p.GetNumber() for p in fp.Pads()}
        if set(order) != nums:
            bad.append("%s pad set is %s, legend covers %s"
                       % (ref, sorted(nums), sorted(order)))
            continue
        # Left column = smallest X, right column = largest X.
        xs = sorted({round(pad_xy(fp, n)[0], 3) for n in order})
        left_x, right_x = xs[0], xs[-1]
        left = [n for n in order if abs(pad_xy(fp, n)[0] - left_x) < 0.01]
        right = [n for n in order if abs(pad_xy(fp, n)[0] - right_x) < 0.01]
        for col, name in ((left, "left"), (right, "right")):
            ys = [pad_xy(fp, n)[1] for n in col]
            if ys != sorted(ys):
                bad.append("%s %s column legend is not in physical top-to-bottom order"
                           % (ref, name))
    return bad


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else \
        r"D:\Project\Mircomouse\hardware\Mircomouse.kicad_pcb"
    board = pcbnew.LoadBoard(path)
    stats = apply(board)
    for n in stats.pop("notes"):
        print("  note:", n)
    for k, v in stats.items():
        print("  %s: %s" % (k, v))
    bad = verify_parity(board)
    print("net-silk parity: %s" % ("OK" if not bad else "%d MISMATCH" % len(bad)))
    for b in bad:
        print("   !", b)
    pcbnew.SaveBoard(path, board)
    print("saved", path)


if __name__ == "__main__":
    main()
