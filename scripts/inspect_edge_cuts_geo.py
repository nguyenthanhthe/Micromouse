with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find all Edge.Cuts lines and arcs
lines = re.findall(r'\(gr_line\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)[^\)]*\(layer\s+"Edge\.Cuts"\)', text)
arcs = re.findall(r'\(gr_arc\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(mid\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)[^\)]*\(layer\s+"Edge\.Cuts"\)', text)

print(f"Edge lines: {len(lines)}, Edge arcs: {len(arcs)}")
for l in lines[:5]:
    print(f"  Line: ({float(l[0]):.2f}, {float(l[1]):.2f}) -> ({float(l[2]):.2f}, {float(l[3]):.2f})")
for a in arcs[:5]:
    print(f"  Arc: ({float(a[0]):.2f}, {float(a[1]):.2f}) -> mid=({float(a[2]):.2f}, {float(a[3]):.2f}) -> ({float(a[4]):.2f}, {float(a[5]):.2f})")
