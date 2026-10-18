with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find mounting holes or holes in PCB
print("=== Mounting Holes in PCB ===")
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(property\s+"Reference"\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)', text, re.DOTALL):
    fp, ref, x, y = m.group(1), m.group(2), float(m.group(3)), float(m.group(4))
    if 'hole' in fp.lower() or 'mount' in fp.lower() or ref.startswith('H'):
        print(f"  {ref:5s} ({fp}) at ({x:.2f}, {y:.2f})")

# Also find any (pad "" np_thru_hole ...) or non-plated holes
print("\n=== All NPTH / Through Hole pads without components ===")
for m in re.finditer(r'\(pad\s+"([^"]*)"\s+(np_thru_hole|thru_hole)\s+\w+\s+\(at\s+([-\d.]+)\s+([-\d.]+)\)\s+\(size\s+([-\d.]+)\s+([-\d.]+)\)\s+\(drill\s+([-\d.]+)\)', text):
    pnum, ptype, x, y, sx, sy, drill = m.groups()
    if ptype == 'np_thru_hole' or pnum == '':
        print(f"  NPTH hole drill={drill}mm at ({float(x):.2f}, {float(y):.2f})")
