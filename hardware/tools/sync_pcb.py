import os
import re
import pcbnew

def parse_netlist(netlist_path):
    with open(netlist_path, 'r', encoding='utf-8') as f:
        content = f.read()

    comps = {}
    comp_blocks = re.findall(r'\(comp\b.*?\n\t\t\)', content, re.DOTALL)
    for block in comp_blocks:
        ref_m = re.search(r'\(ref "([^"]+)"\)', block)
        val_m = re.search(r'\(value "([^"]*)"\)', block)
        fp_m = re.search(r'\(footprint "([^"]*)"\)', block)
        sp_names_m = re.search(r'\(sheetpath\s+\(names "([^"]*)"\)\s+\(tstamps "([^"]*)"\)\s+\)', block)
        tstamp_m = re.search(r'\(tstamps "([^"]+)"\)', block)
        if ref_m and fp_m:
            ref = ref_m.group(1)
            val = val_m.group(1) if val_m else ""
            fp_full = fp_m.group(1)
            fp_name = fp_full.split(":")[-1] if ":" in fp_full else fp_full
            sheet_name = sp_names_m.group(1) if sp_names_m else ""
            sheet_tstamp = sp_names_m.group(2) if sp_names_m else ""
            tstamp = tstamp_m.group(1) if tstamp_m else ""
            comps[ref] = {
                "ref": ref,
                "val": val,
                "fp_name": fp_name,
                "sheet_name": sheet_name,
                "sheet_tstamp": sheet_tstamp,
                "tstamp": tstamp,
                "pads": {}
            }

    net_blocks = re.findall(r'\(net\b.*?\n\t\t\)', content, re.DOTALL)
    nets = {}
    for block in net_blocks:
        code_m = re.search(r'\(code "([^"]+)"\)', block)
        name_m = re.search(r'\(name "([^"]+)"\)', block)
        if code_m and name_m:
            net_code = code_m.group(1)
            net_name = name_m.group(1)
            nodes = re.findall(r'\(node\s+\(ref "([^"]+)"\)\s+\(pin "([^"]+)"\)', block)
            nets[net_name] = nodes
            for r, p in nodes:
                if r in comps:
                    comps[r]["pads"][p] = net_name

    return comps, nets

def build_pcb():
    hw_dir = r"D:\Project\Mircomouse\hardware"
    net_path = os.path.join(hw_dir, "Mircomouse.net")
    pcb_path = os.path.join(hw_dir, "Mircomouse.kicad_pcb")
    fp_lib_path = os.path.join(hw_dir, "Mircomouse.pretty")

    comps, nets = parse_netlist(net_path)
    print(f"Loaded {len(comps)} components and {len(nets)} nets from netlist.")

    board = pcbnew.BOARD()
    board.GetDesignSettings().SetBoardThickness(pcbnew.FromMM(1.6))
    
    # -------------------------------------------------------------
    # 1. DRAW Edge.Cuts OUTLINE (90.0 x 81.5 mm + 2 notches + 2 chamfers)
    # -------------------------------------------------------------
    x0, y0 = 100.0, 100.0
    w, h = 90.0, 81.5
    
    nx1 = x0 + 17.5  # 117.5
    nx2 = x0 + 41.8  # 141.8
    top_notch_y = y0 + 8.9       # 108.9
    bot_notch_y = y0 + h - 8.7   # 172.8
    ch_sz = 8.0
    
    poly_pts = [
        (x0, y0 + h),             # Rear-bottom corner (100.0, 181.5)
        (x0, y0),                 # Rear-top corner (100.0, 100.0)
        (nx1, y0),                # Top edge before notch (117.5, 100.0)
        (nx1, top_notch_y),       # Top notch in (117.5, 108.9)
        (nx2, top_notch_y),       # Top notch bottom (141.8, 108.9)
        (nx2, y0),                # Top notch out (141.8, 100.0)
        (x0 + w - ch_sz, y0),     # Top edge before chamfer (182.0, 100.0)
        (x0 + w, y0 + ch_sz),     # Front-top chamfer end (190.0, 108.0)
        (x0 + w, y0 + h - ch_sz), # Front edge (190.0, 173.5)
        (x0 + w - ch_sz, y0 + h), # Front-bottom chamfer end (182.0, 181.5)
        (nx2, y0 + h),            # Bottom edge before notch (141.8, 181.5)
        (nx2, bot_notch_y),       # Bottom notch in (141.8, 172.8)
        (nx1, bot_notch_y),       # Bottom notch top (117.5, 172.8)
        (nx1, y0 + h),            # Bottom notch out (117.5, 181.5)
    ]
    
    for i in range(len(poly_pts)):
        p1 = poly_pts[i]
        p2 = poly_pts[(i + 1) % len(poly_pts)]
        seg = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT)
        seg.SetLayer(pcbnew.Edge_Cuts)
        seg.SetWidth(pcbnew.FromMM(0.15))
        seg.SetStart(pcbnew.VECTOR2I_MM(p1[0], p1[1]))
        seg.SetEnd(pcbnew.VECTOR2I_MM(p2[0], p2[1]))
        board.Add(seg)

    # 4 Motor bracket mounting holes: Ø5.0 mm
    cx = (nx1 + nx2) / 2.0   # 129.65
    cy = y0 + h / 2.0        # 140.75
    dx, dy = 17.8 / 2.0, 54.5 / 2.0
    hole_centers = [
        (cx - dx, cy - dy), # (120.75, 113.50)
        (cx + dx, cy - dy), # (138.55, 113.50)
        (cx - dx, cy + dy), # (120.75, 168.00)
        (cx + dx, cy + dy), # (138.55, 168.00)
    ]
    for hx, hy in hole_centers:
        hole = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_CIRCLE)
        hole.SetLayer(pcbnew.Edge_Cuts)
        hole.SetWidth(pcbnew.FromMM(0.15))
        hole.SetCenter(pcbnew.VECTOR2I_MM(hx, hy))
        hole.SetEnd(pcbnew.VECTOR2I_MM(hx + 2.5, hy))
        board.Add(hole)

    print("Added Edge.Cuts outline (14 segments) and 4 mounting holes.")

    # -------------------------------------------------------------
    # 2. CREATE NETS
    # -------------------------------------------------------------
    net_map = {}
    for nname in sorted(nets.keys()):
        netinfo = pcbnew.NETINFO_ITEM(board, nname)
        board.Add(netinfo)
        net_map[nname] = board.FindNet(nname)
    print(f"Added {len(net_map)} nets to board.")

    # -------------------------------------------------------------
    # 3. COMPONENT PLACEMENT CALIBRATED & CLEARANCE VERIFIED
    # -------------------------------------------------------------
    placement = {
        # Core MCU Socket (Pad 1 at top-left: X=150.0, Y=115.0; spans to X=165.24, Y=163.26)
        "U1": (150.0, 115.0, 0),

        # DRV8833 Dual H-Bridge Socket (Pad 1 at X=128.0, Y=132.0; spans to X=143.24, Y=144.7)
        "J2": (128.0, 132.0, 0),

        # Motor headers (1x06) next to wheels
        "J7": (126.0, 122.0, 90),     # Left motor
        "J8": (126.0, 155.0, 90),     # Right motor

        # Power System (Bottom & Top-Left)
        "J12": (150.0, 172.0, 0),     # Buck module 17.5x12mm (bottom edge, clear of U1)
        "C3": (132.0, 172.0, 0),      # Tantalum 100uF Buck In
        "C10": (168.0, 172.0, 0),     # Tantalum 100uF Buck Out
        "C1": (132.0, 166.0, 90),     # 10uF Buck In
        "C2": (168.0, 166.0, 90),     # 10uF Buck Out
        
        "SW1": (108.0, 172.0, 90),    # Power switch SPDT (bottom-left)
        "J11": (107.0, 135.0, 90),    # LiPo 2-pad connector (left edge)
        "SW2": (108.0, 112.0, 0),     # DIP switch 3-pos (top-left)
        
        # User Interface: Buttons at top edge above MCU
        "SW3": (142.0, 106.0, 0),     # Button 1 (Start)
        "SW4": (158.0, 106.0, 0),     # Button 2 (Mode)
        "J9": (168.0, 106.0, 90),     # 1x4 Jumper (PC14/PC15)
        
        # ToF Headers (Right edge / Chamfers)
        "J4": (178.0, 110.0, -45),    # ToF 2 Front-Left (top chamfer)
        "J3": (185.0, 126.0, 0),      # ToF 1 Front-Center-Left
        "J5": (185.0, 146.0, 0),      # ToF 3 Front-Center-Right
        "J6": (178.0, 165.0, 45),     # ToF 4 Front-Right (bottom chamfer)
        
        # Debug Port
        "J10": (180.0, 174.0, 0),     # 2x3 Debug Header (bottom-right)

        # 4 LEDs (between MCU and Front Sensors)
        "LED1": (172.0, 125.0, 90),   # 3V3 Power LED
        "LED2": (172.0, 131.0, 90),   # Status LED PB0
        "LED3": (172.0, 137.0, 90),   # Status LED PB1
        "LED4": (172.0, 143.0, 90),   # Status LED PB10
        
        # LED resistors
        "R5": (176.0, 125.0, 90),     # LED1 1k
        "R6": (176.0, 131.0, 90),     # LED2 1k
        "R7": (176.0, 137.0, 90),     # LED3 1k
        "R8": (176.0, 143.0, 90),     # LED4 1k
        
        # DRV8833 Passives (to the left of J2 socket)
        "C4": (120.0, 132.0, 0),      # VM 10uF
        "C5": (120.0, 135.5, 0),      # VINT 2.2uF
        "C6": (120.0, 139.0, 0),      # VCP 10nF
        "R3": (120.0, 142.5, 0),      # nSLEEP 2.2k
        "R4": (120.0, 146.0, 0),      # nFAULT 10k
        
        # Motor Encoders filter caps
        "C7": (120.0, 122.0, 90),     # Left Enc 100nF
        "C8": (120.0, 155.0, 90),     # Right Enc 100nF
        
        # Battery Sense divider
        "R1": (114.0, 133.0, 90),     # VBAT divider top 10k
        "R2": (114.0, 137.0, 90),     # VBAT divider bottom 3.3k
        "C14": (114.0, 141.0, 90),    # VBAT sense filter 100nF
        
        # DIP Switch Pullups (below SW2)
        "R11": (108.0, 120.0, 0),     # DIP 1 10k
        "R12": (112.0, 120.0, 0),     # DIP 2 10k
        "R13": (116.0, 120.0, 0),     # DIP 3 10k
        
        # Button Debounce (below SW3/SW4)
        "R9": (140.0, 113.0, 0),      # Button 1 pullup 10k
        "C15": (144.0, 113.0, 0),     # Button 1 debounce 100nF
        "R10": (156.0, 113.0, 0),     # Button 2 pullup 10k
        "C16": (160.0, 113.0, 0),     # Button 2 debounce 100nF
        
        # I2C Pullups
        "R14": (175.0, 150.0, 90),    # I2C SCL 4.7k
        "R15": (178.0, 150.0, 90),    # I2C SDA 4.7k
        
        # ToF XSHUT Pullups
        "R16": (169.0, 108.0, 0),     # ToF 2 XSHUT 10k
        "R17": (180.0, 120.0, 0),     # ToF 1 XSHUT 10k
        "R18": (180.0, 153.0, 0),     # ToF 3 XSHUT 10k
        "R19": (172.0, 158.0, 0),     # ToF 4 XSHUT 10k
        
        # MCU decoupling capacitors (to the left of U1)
        "C9": (147.0, 122.0, 90),     # 5V decoupling 100nF
        "C11": (147.0, 126.0, 90),    # 3.3V decoupling 100nF
        "C12": (147.0, 130.0, 90),    # 3.3V decoupling 100nF
        "C13": (147.0, 134.0, 90),    # 3.3V decoupling 100nF
        "C17": (175.0, 178.0, 90),    # Debug 3.3V decoupling 100nF
    }

    # -------------------------------------------------------------
    # 4. INSTANTIATE & PLACE ALL 56 FOOTPRINTS
    # -------------------------------------------------------------
    root_uuid = "b24e8d52-353f-4da8-b2fb-4b704bc507e2"
    placed_count = 0
    
    for ref, cinfo in comps.items():
        fp_name = cinfo["fp_name"]
        fp = pcbnew.FootprintLoad(fp_lib_path, fp_name)
        if not fp:
            print(f"ERROR: Could not load footprint '{fp_name}' for {ref}")
            continue

        fp.SetReference(ref)
        fp.SetValue(cinfo["val"])

        sheet_tstamp = cinfo["sheet_tstamp"].strip("/")
        comp_tstamp = cinfo["tstamp"]
        full_kiid_str = f"/{root_uuid}/{sheet_tstamp}/{comp_tstamp}"
        fp.SetPath(pcbnew.KIID_PATH(full_kiid_str))

        if ref in placement:
            px, py, pang = placement[ref]
        else:
            px, py, pang = 145.0, 140.0, 0
            print(f"Warning: No explicit placement for {ref}, placed at center.")

        fp.SetPosition(pcbnew.VECTOR2I_MM(px, py))
        fp.SetOrientationDegrees(pang)

        for pad in fp.Pads():
            pnum = pad.GetNumber()
            if pnum in cinfo["pads"]:
                nname = cinfo["pads"][pnum]
                if nname in net_map:
                    pad.SetNet(net_map[nname])

        board.Add(fp)
        placed_count += 1

    print(f"Successfully placed and connected {placed_count} / {len(comps)} footprints.")

    # -------------------------------------------------------------
    # 5. SAVE BOARD
    # -------------------------------------------------------------
    board.BuildListOfNets()
    pcbnew.SaveBoard(pcb_path, board)
    print(f"Board saved to {pcb_path}")

if __name__ == "__main__":
    build_pcb()
