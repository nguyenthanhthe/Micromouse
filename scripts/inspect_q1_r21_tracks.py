# Inspect existing segments around Q1 and R21 in detail
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
lines = text.splitlines()

print("All segments with X between 104 and 112, Y between 125 and 132:")
in_seg = False
seg_lines = []
for l in lines:
    if '(segment' in l:
        in_seg = True
        seg_lines = [l]
    elif in_seg:
        seg_lines.append(l)
        if l.strip() == ')':
            blk = '\n'.join(seg_lines)
            # check coords
            m = re.findall(r'\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)', blk)
            if m:
                x1, y1, x2, y2 = map(float, m[0])
                if (104 <= x1 <= 112 or 104 <= x2 <= 112) and (125 <= y1 <= 135 or 125 <= y2 <= 135):
                    # extract net and layer
                    net_m = re.search(r'\(net\s+"([^"]+)"\)', blk)
                    layer_m = re.search(r'\(layer\s+"([^"]+)"\)', blk)
                    net = net_m.group(1) if net_m else '?'
                    layer = layer_m.group(1) if layer_m else '?'
                    width_m = re.search(r'\(width\s+([-\d.]+)\)', blk)
                    w = width_m.group(1) if width_m else '?'
                    print(f"[{layer}] net={net} w={w}: ({x1}, {y1}) -> ({x2}, {y2})")
            in_seg = False
