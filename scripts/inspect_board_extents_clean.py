with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find all gr_line and gr_arc on Edge.Cuts
xs = []
ys = []
for m in re.finditer(r'\(gr_(?:line|arc)\s+.*?\((?:start|end|mid)\s+([-\d.]+)\s+([-\d.]+)\).*?\(layer\s+"Edge\.Cuts"\)', text, re.DOTALL):
    blk = m.group(0)
    pts = re.findall(r'\((?:start|end|mid)\s+([-\d.]+)\s+([-\d.]+)\)', blk)
    for px, py in pts:
        xs.append(float(px))
        ys.append(float(py))

print(f"Total Edge.Cuts points: {len(xs)}")
print(f"X range: [{min(xs):.2f}, {max(xs):.2f}], Width = {max(xs) - min(xs):.2f} mm")
print(f"Y range: [{min(ys):.2f}, {max(ys):.2f}], Height = {max(ys) - min(ys):.2f} mm")
