import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

def show_net_segments(target_net):
    print(f"\n--- Segments of {target_net} ---")
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
        if net == target_net:
            print(f"  ({x1:7.2f}, {y1:7.2f}) -> ({x2:7.2f}, {y2:7.2f})  w={w:4.2f}  lay={lay}")

show_net_segments('+5V0')
show_net_segments('MOT_L_P')
show_net_segments('MOT_L_N')
show_net_segments('MOT_R_P')
show_net_segments('MOT_R_N')
