import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Find Edge.Cuts bounding box
gr_lines = re.findall(r'\(gr_line\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(stroke[^)]+\)\s+\(layer\s+"Edge\.Cuts"\)', text)
xs = []
ys = []
for x1, y1, x2, y2 in gr_lines:
    xs.extend([float(x1), float(x2)])
    ys.extend([float(y1), float(y2)])

print(f"PCB Bounding box: X=[{min(xs):.2f}, {max(xs):.2f}], Y=[{min(ys):.2f}, {max(ys):.2f}]")
print(f"Width (dX) = {max(xs)-min(xs):.2f} mm, Height (dY) = {max(ys)-min(ys):.2f} mm")

# Find connectors or footprints: J1, J2, J7, J8, etc.
fps = re.findall(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\).*?\(property\s+"Reference"\s+"([^"]+)"', text, re.DOTALL)
for fp, x, y, rot, ref in fps:
    if any(k in ref for k in ['J7', 'J8', 'J1', 'J2', 'H1', 'H2', 'H3', 'H4', 'SENS']):
        print(f"{ref:6s} at ({float(x):.2f}, {float(y):.2f}) rot={rot}  fp={fp}")
