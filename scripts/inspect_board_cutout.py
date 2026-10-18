# Verify board polygon
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

import re
lines = re.findall(r'\(gr_line\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layer\s+"Edge\.Cuts"\)', content)
arcs = re.findall(r'\(gr_arc\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(mid\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layer\s+"Edge\.Cuts"\)', content)

print("Edge cuts segments near Y in [55, 75]:")
for l in lines:
    x1, y1, x2, y2 = float(l[0]), float(l[1]), float(l[2]), float(l[3])
    if max(y1, y2) < 75:
        print(f"  Line: ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
for a in arcs:
    x1, y1, x2, y2 = float(a[0]), float(a[1]), float(a[2]), float(a[3])
    if max(y1, y2) < 75:
        print(f"  Arc: ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")

print(f"\nH1: (121.54, 70.30)")
print(f"H2: (139.70, 70.25)")
