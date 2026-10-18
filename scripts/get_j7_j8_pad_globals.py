with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

def get_pads(ref):
    idx = text.find(f'"Reference" "{ref}"')
    start = text.rfind('(footprint', 0, idx)
    # find closing
    depth = 0
    end = start
    for i in range(start, len(text)):
        if text[i] == '(': depth += 1
        elif text[i] == ')':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    fp_text = text[start:end]
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', fp_text)
    fp_x, fp_y = float(at_m.group(1)), float(at_m.group(2))
    fp_rot = float(at_m.group(3)) if at_m.group(3) else 0.0
    print(f"=== {ref} Footprint at ({fp_x}, {fp_y}, rot={fp_rot}) ===")
    
    pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\).*?\(net\s+"([^"]*)"\)', fp_text, re.DOTALL)
    for pnum, px, py, net in sorted(pads, key=lambda x: int(x[0])):
        px, py = float(px), float(py)
        # compute global
        # rot in kicad
        rad = math.radians(-fp_rot)
        gx = fp_x + px * math.cos(rad) - py * math.sin(rad)
        gy = fp_y + px * math.sin(rad) + py * math.cos(rad)
        print(f"  Pad {pnum}: local=({px:5.2f}, {py:5.2f}) -> global=({gx:6.2f}, {gy:6.2f}) | Net={net}")

import math
get_pads("J7")
get_pads("J8")
