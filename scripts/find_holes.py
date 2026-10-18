import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# KiCad 8 footprint pattern
fps = re.findall(r'\(footprint\s+"([^"]+)".*?\(property\s+"Reference"\s+"(H[1-4])".*?\)', text, re.DOTALL)
for fp in re.finditer(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\).*?\(property\s+"Reference"\s+"(H[1-4])"', text, re.DOTALL):
    print(f"{fp.group(5)}: footprint={fp.group(1)}, at=({fp.group(2)}, {fp.group(3)}), rot={fp.group(4)}")

# Let's also look for footprints with H1, H2, H3, H4 in any property
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?.*?\n\s+\(property\s+"Reference"\s+"([^"]+)"', text, re.DOTALL):
    ref = m.group(5)
    if ref in ['H1', 'H2', 'H3', 'H4']:
        print(f"Ref: {ref}, pos: ({m.group(2)}, {m.group(3)}), rot: {m.group(4)}")
