"""Phase 1 placement + Phase 5 silkscreen generator for the UET Micromouse board.

Rebuilds hardware/Mircomouse.kicad_pcb from the schematic netlist, so a run is
fully deterministic and idempotent: same netlist + same coordinate dictionary +
same library always produce the same board file.

Pipeline (the convergence loop from docs/PCB_ROUTING_PLAN.md section 0.2):

  1. Edge.Cuts outline, mounting holes and the full net list
  2. every footprint from hardware/Mircomouse.pretty at its Phase 1 coordinate
  3. Phase 5 silkscreen legend (hardware/tools/silkscreen.py)
  4. net-silk parity report

The board frame used throughout the plan is origin (100, 100) with a
90.0 x 81.5 mm outline.  PLACEMENT below is written in that frame.

Phase 1 changes, each forced by a DRC error or a mechanical keepout:

  C1   space for C3 next to mounting holes H3/H4
  C3   was straddling the bottom wheel-notch ceiling (copper_edge_clearance)
  C9/C11/C12/C13  grouped beside U1 so decoupling runs rail -> cap -> IC pin
  C15  margin from mounting hole H2
  C16  was inside the U1 courtyard (courtyards_overlap)
  C17  follows the relocated J10
  J9   was inside the relocated SW3 courtyard (courtyards_overlap)
  J10  the 45 degree J6 header leaves no room in the bottom-right corner
  R9   was sitting on mounting hole H2 (copper_edge_clearance)
  R10  was inside the U1 courtyard (courtyards_overlap)
  R16  was inside the relocated J9 courtyard (courtyards_overlap)
  SW2  courtyard intruded on the mounting hole H1 keepout
  SW3  pads were outside Edge.Cuts, inside the top wheel notch
  SW4  paired with SW3 in the top band
"""
import math
import os
import re
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW_DIR = os.path.dirname(HERE)
sys.path.insert(0, HERE)

import silkscreen  # noqa: E402

# ---------------------------------------------------------------- board frame
X0, Y0 = 100.0, 100.0
W, H = 90.0, 81.5

NOTCH_X1 = X0 + 17.5            # 117.5
NOTCH_X2 = X0 + 41.8            # 141.8
NOTCH_TOP_Y = Y0 + 8.9          # 108.9
NOTCH_BOT_Y = Y0 + H - 8.7      # 172.8
CHAMFER = 8.0

HOLE_D = 2.4  # M2 screw clearance (2.4 mm diameter, 1.2 mm radius)
HOLE_R = HOLE_D / 2.0
HOLE_DX = 17.8 / 2.0
HOLE_DY = 54.5 / 2.0
HOLE_CX = (NOTCH_X1 + NOTCH_X2) / 2.0    # 129.65
HOLE_CY = Y0 + H / 2.0                   # 140.75
MOUNTING_HOLES = [
    (HOLE_CX - HOLE_DX, HOLE_CY - HOLE_DY),   # 120.75, 113.50
    (HOLE_CX + HOLE_DX, HOLE_CY - HOLE_DY),   # 138.55, 113.50
    (HOLE_CX - HOLE_DX, HOLE_CY + HOLE_DY),   # 120.75, 168.00
    (HOLE_CX + HOLE_DX, HOLE_CY + HOLE_DY),   # 138.55, 168.00
]

R_FILLET = 2.5

# ------------------------------------------------------- Phase 1 coordinates
# (x_mm, y_mm, rotation_deg), plan frame.
#   rear strip   x 100.0 - 117.5  battery, power switch, DIP switch, sense divider, D1
#   wheel wells  x 117.5 - 141.8  motor headers, DRV8833 socket, VM bulk caps, IMU U2
#   centre       x 141.8 - 190.0  MCU socket, ToF array, LEDs, debug port
#   top band     y 100.0 - 113.6  buttons, jumpers, ToF pull-ups
#   bottom band  y 165.0 - 181.5  buck converter, bulk caps, debug header
PLACEMENT = {
    "U1": (150.0, 115.0, 0),        # STM32 2x20 socket, pad 1 top-left
    "J2": (128.0, 132.0, 0),        # DRV8833 2x06 socket
    "J7": (126.0, 122.0, 90),       # left N20 motor + encoder
    "J8": (126.0, 155.0, 90),       # right N20 motor + encoder

    "C4": (120.0, 132.0, 0),
    "C5": (120.0, 135.5, 0),        # 100uF VM bulk
    "C6": (120.0, 139.0, 0),
    "R3": (120.0, 142.5, 0),
    "R4": (120.0, 146.0, 0),
    "C7": (120.0, 122.0, 90),
    "C8": (120.0, 155.0, 90),

    "J11": (107.0, 135.0, 90),      # LiPo 2-pad
    "SW1": (108.0, 172.0, 90),      # power switch
    "D1": (115.0, 172.0, 90),       # SS34 reverse polarity protection diode
    "J12": (153.0, 173.0, 0),       # buck module (clears notch edge and mounting hole H4)
    "C3": (126.0, 162.0, 0),        # 100uF buck input bulk
    "C16": (138.5, 159.0, 0),
    "C1": (132.0, 166.0, 90),
    "C2": (168.0, 166.0, 90),
    "C10": (168.0, 172.0, 0),
    "C15": (144.0, 113.0, 0),       # +BATT HF bypass
    "R1": (114.0, 133.0, 90),       # VBAT divider 100k
    "R2": (114.0, 137.0, 90),       # VBAT divider 33k
    "C14": (114.0, 141.0, 90),

    # IMU MPU6050 in rear strip (completely clear of motor socket, wheels, and debug)
    "U2": (110.0, 145.0, 0),        # MPU6050 6-DoF IMU module
    "C18": (106.0, 145.0, 90),      # 100nF decoupling cap for U2

    "SW3": (151.0, 103.2, 0),       # MODE button (PB5)
    "SW4": (164.5, 103.2, 0),       # START button (PA15)
    "R9": (145.5, 108.6, 0),        # BTN_START pull-up, below SW3
    "J9": (174.264, 105.272, 90),   # PC14/PC15 jumpers

    "SW2": (108.0, 112.0, 0),       # 3-position DIP switch
    "R10": (103.0, 105.0, 0),       # DIP_SW1 pull-up
    "R11": (108.0, 120.0, 0),       # DIP_SW2 pull-up
    "R12": (112.0, 120.0, 0),       # DIP_SW3 pull-up
    "R13": (116.0, 120.0, 0),       # XSHUT_1 pull-up

    "J4": (178.0, 110.0, -45),      # ToF front-left 45 deg (top chamfer)
    "J3": (185.0, 126.0, 15),       # ToF front-centre-left (angled +15 deg)
    "J5": (185.0, 146.0, -15),      # ToF front-centre-right (angled -15 deg)
    "J6": (178.0, 165.0, 45),       # ToF front-right 45 deg (bottom chamfer)
    "R14": (175.0, 150.0, 90),      # XSHUT_2 pull-up
    "R15": (178.0, 150.0, 90),      # XSHUT_3 pull-up
    "R16": (172.0, 150.0, 90),      # XSHUT_4 pull-up
    "R17": (180.0, 120.0, 0),       # LED2 series 220R

    "LED1": (172.0, 125.0, 90),     # 3V3 Power LED
    "LED2": (172.0, 131.0, 90),     # STAT1 (PB0)
    "LED3": (172.0, 137.0, 90),     # STAT2 (PB1)
    "LED4": (172.0, 143.0, 90),     # STAT3 (PB10)
    "LED5": (187.5, 114.0, 0),      # Front-Left Headlight
    "R20": (183.0, 114.0, 0),       # Headlight L series 470R
    "LED6": (187.5, 161.0, 0),      # Front-Right Headlight
    "R21": (187.5, 166.0, 0),       # Headlight R series 470R

    "R5": (179.0, 125.0, 90),       # I2C1_SCL pull-up 4.7k
    "R6": (179.0, 131.0, 90),       # I2C1_SDA pull-up 4.7k
    "R7": (179.0, 137.0, 90),       # LED1 series 470R
    "R8": (179.0, 143.0, 90),       # BTN_MODE pull-up

    "C9": (147.0, 122.0, 90),       # MCU decoupling column, beside U1
    "C11": (147.0, 126.0, 90),
    "C12": (147.0, 130.0, 90),
    "C13": (147.0, 134.0, 90),

    "J10": (173.0, 174.0, 0),       # 2x03 debug header
    "C17": (173.27, 169.5, 0),
    "R18": (180.0, 161.0, 0),       # LED3 series 220R
    "R19": (172.0, 158.0, 0),       # LED4 series 220R
}

ROOT_UUID = "b24e8d52-353f-4da8-b2fb-4b704bc507e2"

# Parts fitted to the underside.  SW2 is a bottom-mounted 3-position DIP switch
# (docs/BOM.md "Mat duoi", docs/RECON_FINDINGS.md "mat duoi board", and section
# 5.4 which marks it on B.SilkS), so its legend must be mirrored on the back.
BOTTOM_MOUNTED = {"SW2"}


def parse_netlist(netlist_path):
    with open(netlist_path, "r", encoding="utf-8") as fh:
        content = fh.read()

    comps = {}
    for block in re.findall(r"\(comp\b.*?\n\t\t\)", content, re.DOTALL):
        ref_m = re.search(r'\(ref "([^"]+)"\)', block)
        fp_m = re.search(r'\(footprint "([^"]*)"\)', block)
        val_m = re.search(r'\(value "([^"]*)"\)', block)
        sp_m = re.search(
            r'\(sheetpath\s+\(names "([^"]*)"\)\s+\(tstamps "([^"]*)"\)\s+\)', block)
        ts_m = re.search(r'\(tstamps "([^"]+)"\)', block)
        if ref_m and fp_m:
            full = fp_m.group(1)
            comps[ref_m.group(1)] = {
                "val": val_m.group(1) if val_m else "",
                "fp_name": full.split(":")[-1] if ":" in full else full,
                "sheet_tstamp": sp_m.group(2) if sp_m else "",
                "tstamp": ts_m.group(1) if ts_m else "",
                "pads": {},
            }

    nets = {}
    for block in re.findall(r"\(net\b.*?\n\t\t\)", content, re.DOTALL):
        name_m = re.search(r'\(name "([^"]+)"\)', block)
        if not name_m:
            continue
        name = name_m.group(1)
        nodes = re.findall(r'\(node\s+\(ref "([^"]+)"\)\s+\(pin "([^"]+)"\)', block)
        nets[name] = nodes
        for r, p in nodes:
            if r in comps:
                comps[r]["pads"][p] = name
    return comps, nets


def add_seg(board, p1, p2):
    seg = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT)
    seg.SetLayer(pcbnew.Edge_Cuts)
    seg.SetWidth(pcbnew.FromMM(0.15))
    seg.SetStart(pcbnew.VECTOR2I_MM(p1[0], p1[1]))
    seg.SetEnd(pcbnew.VECTOR2I_MM(p2[0], p2[1]))
    board.Add(seg)
    return seg


def add_arc(board, p_start, p_mid, p_end):
    arc = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_ARC)
    arc.SetLayer(pcbnew.Edge_Cuts)
    arc.SetWidth(pcbnew.FromMM(0.15))
    arc.SetArcGeometry(
        pcbnew.VECTOR2I_MM(p_start[0], p_start[1]),
        pcbnew.VECTOR2I_MM(p_mid[0], p_mid[1]),
        pcbnew.VECTOR2I_MM(p_end[0], p_end[1])
    )
    board.Add(arc)
    return arc


def draw_outline(board):
    """90.0 x 81.5 mm body with 2.5 mm filleted corners, wheel cutouts, chamfers, and M2 holes."""
    r = R_FILLET
    diag = r * (1.0 - math.sqrt(0.5))

    # Rear edge: X = X0, from Y0 + H - r to Y0 + r
    add_seg(board, (X0, Y0 + H - r), (X0, Y0 + r))
    # Top-rear corner fillet (R=2.5mm)
    add_arc(board, (X0, Y0 + r), (X0 + diag, Y0 + diag), (X0 + r, Y0))

    # Top edge before notch
    add_seg(board, (X0 + r, Y0), (NOTCH_X1 - r, Y0))
    # Top notch outer left fillet
    add_arc(board, (NOTCH_X1 - r, Y0), (NOTCH_X1 - diag, Y0 + diag), (NOTCH_X1, Y0 + r))

    # Top notch left inner wall
    add_seg(board, (NOTCH_X1, Y0 + r), (NOTCH_X1, NOTCH_TOP_Y - r))
    # Top notch inner left corner fillet
    mid3 = (NOTCH_X1 + r - r * math.sqrt(0.5), NOTCH_TOP_Y - r + r * math.sqrt(0.5))
    add_arc(board, (NOTCH_X1, NOTCH_TOP_Y - r), mid3, (NOTCH_X1 + r, NOTCH_TOP_Y))

    # Top notch bottom wall
    add_seg(board, (NOTCH_X1 + r, NOTCH_TOP_Y), (NOTCH_X2 - r, NOTCH_TOP_Y))
    # Top notch inner right corner fillet
    mid4 = (NOTCH_X2 - r + r * math.sqrt(0.5), NOTCH_TOP_Y - r + r * math.sqrt(0.5))
    add_arc(board, (NOTCH_X2 - r, NOTCH_TOP_Y), mid4, (NOTCH_X2, NOTCH_TOP_Y - r))

    # Top notch right wall
    add_seg(board, (NOTCH_X2, NOTCH_TOP_Y - r), (NOTCH_X2, Y0 + r))
    # Top notch outer right fillet
    mid5 = (NOTCH_X2 + diag, Y0 + diag)
    add_arc(board, (NOTCH_X2, Y0 + r), mid5, (NOTCH_X2 + r, Y0))

    # Top edge after notch to chamfer
    add_seg(board, (NOTCH_X2 + r, Y0), (X0 + W - CHAMFER, Y0))
    # Top-front chamfer (45 deg)
    add_seg(board, (X0 + W - CHAMFER, Y0), (X0 + W, Y0 + CHAMFER))
    # Front edge
    add_seg(board, (X0 + W, Y0 + CHAMFER), (X0 + W, Y0 + H - CHAMFER))
    # Bottom-front chamfer (45 deg)
    add_seg(board, (X0 + W, Y0 + H - CHAMFER), (X0 + W - CHAMFER, Y0 + H))

    # Bottom edge before notch
    add_seg(board, (X0 + W - CHAMFER, Y0 + H), (NOTCH_X2 + r, Y0 + H))
    # Bottom notch outer right fillet
    mid6 = (NOTCH_X2 + diag, Y0 + H - diag)
    add_arc(board, (NOTCH_X2 + r, Y0 + H), mid6, (NOTCH_X2, Y0 + H - r))

    # Bottom notch right wall
    add_seg(board, (NOTCH_X2, Y0 + H - r), (NOTCH_X2, NOTCH_BOT_Y + r))
    # Bottom notch inner right fillet
    mid7 = (NOTCH_X2 - r + r * math.sqrt(0.5), NOTCH_BOT_Y + r - r * math.sqrt(0.5))
    add_arc(board, (NOTCH_X2, NOTCH_BOT_Y + r), mid7, (NOTCH_X2 - r, NOTCH_BOT_Y))

    # Bottom notch ceiling wall
    add_seg(board, (NOTCH_X2 - r, NOTCH_BOT_Y), (NOTCH_X1 + r, NOTCH_BOT_Y))
    # Bottom notch inner left fillet
    mid8 = (NOTCH_X1 + r - r * math.sqrt(0.5), NOTCH_BOT_Y + r - r * math.sqrt(0.5))
    add_arc(board, (NOTCH_X1 + r, NOTCH_BOT_Y), mid8, (NOTCH_X1, NOTCH_BOT_Y + r))

    # Bottom notch left wall
    add_seg(board, (NOTCH_X1, NOTCH_BOT_Y + r), (NOTCH_X1, Y0 + H - r))
    # Bottom notch outer left fillet
    mid9 = (NOTCH_X1 - diag, Y0 + H - diag)
    add_arc(board, (NOTCH_X1, Y0 + H - r), mid9, (NOTCH_X1 - r, Y0 + H))

    # Bottom edge after notch to rear corner
    add_seg(board, (NOTCH_X1 - r, Y0 + H), (X0 + r, Y0 + H))
    # Bottom-rear corner fillet
    mid10 = (X0 + diag, Y0 + H - diag)
    add_arc(board, (X0 + r, Y0 + H), mid10, (X0, Y0 + H - r))

    # 4 M2 Mounting holes
    for hx, hy in MOUNTING_HOLES:
        hole = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_CIRCLE)
        hole.SetLayer(pcbnew.Edge_Cuts)
        hole.SetWidth(pcbnew.FromMM(0.15))
        hole.SetCenter(pcbnew.VECTOR2I_MM(hx, hy))
        hole.SetEnd(pcbnew.VECTOR2I_MM(hx + HOLE_R, hy))
        board.Add(hole)


def save_board(board, pcb_path):
    """Save the board without letting pcbnew clobber the project file.

    pcbnew.SaveBoard() rewrites the sibling .kicad_pro and clears its
    `schematic.top_level_sheets` list.  That linkage is what makes KiCad treat
    the design as one annotated project instead of a set of loose sheets, so the
    project file is snapshotted and restored around the save.
    """
    pro_path = os.path.splitext(pcb_path)[0] + ".kicad_pro"
    saved = None
    if os.path.exists(pro_path):
        with open(pro_path, "rb") as fh:
            saved = fh.read()

    pcbnew.SaveBoard(pcb_path, board)

    if saved is not None:
        with open(pro_path, "rb") as fh:
            now = fh.read()
        if now != saved:
            with open(pro_path, "wb") as fh:
                fh.write(saved)
            print("restored %s (pcbnew had rewritten it)"
                  % os.path.basename(pro_path))


def build_pcb():
    net_path = os.path.join(HW_DIR, "Mircomouse.net")
    pcb_path = os.path.join(HW_DIR, "Mircomouse.kicad_pcb")
    lib_path = os.path.join(HW_DIR, "Mircomouse.pretty")

    comps, nets = parse_netlist(net_path)
    print("netlist: %d components, %d nets" % (len(comps), len(nets)))

    missing = sorted(r for r in comps if r not in PLACEMENT)
    extra = sorted(r for r in PLACEMENT if r not in comps)
    if missing or extra:
        raise SystemExit("placement mismatch: missing=%s extra=%s" % (missing, extra))

    board = pcbnew.BOARD()
    board.GetDesignSettings().SetBoardThickness(pcbnew.FromMM(1.6))

    draw_outline(board)
    print("Edge.Cuts: 14 segments + %d mounting holes" % len(MOUNTING_HOLES))

    net_map = {}
    for name in sorted(nets):
        board.Add(pcbnew.NETINFO_ITEM(board, name))
        net_map[name] = board.FindNet(name)
    print("nets on board: %d" % len(net_map))

    for ref, info in comps.items():
        fp = pcbnew.FootprintLoad(lib_path, info["fp_name"])
        if fp is None:
            raise SystemExit("could not load %s for %s" % (info["fp_name"], ref))

        fp.SetReference(ref)
        fp.SetValue(info["val"])
        fp.SetPath(pcbnew.KIID_PATH("/%s/%s/%s" % (
            ROOT_UUID, info["sheet_tstamp"].strip("/"), info["tstamp"])))

        px, py, rot = PLACEMENT[ref]
        fp.SetPosition(pcbnew.VECTOR2I_MM(px, py))
        if ref in BOTTOM_MOUNTED:
            # Flip must happen while the footprint is attached to the board;
            # pcbnew mirrors the geometry and the reference text with it.
            board.Add(fp)
            fp.Flip(pcbnew.VECTOR2I_MM(px, py), False)
            fp.SetPosition(pcbnew.VECTOR2I_MM(px, py))
            fp.SetOrientationDegrees(rot)
        else:
            fp.SetOrientationDegrees(rot)

        for pad in fp.Pads():
            net = info["pads"].get(pad.GetNumber())
            if net and net in net_map:
                pad.SetNet(net_map[net])

        if ref not in BOTTOM_MOUNTED:
            board.Add(fp)

    board.BuildListOfNets()
    print("footprints placed: %d" % len(board.GetFootprints()))

    stats = silkscreen.apply(board)
    for note in stats.pop("notes"):
        print("  note:", note)
    for k, v in stats.items():
        print("  %s: %s" % (k, v))

    bad = silkscreen.verify_parity(board) + silkscreen.verify_pin_order(board)
    print("net-silk parity: %s" % ("OK" if not bad else "%d MISMATCH" % len(bad)))
    for b in bad:
        print("   !", b)

    save_board(board, pcb_path)
    print("saved %s" % pcb_path)


if __name__ == "__main__":
    build_pcb()
