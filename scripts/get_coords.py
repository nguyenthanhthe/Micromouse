import re

with open(r'hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8', errors='ignore') as f:
    pcb = f.read()

# Match footprints
fps = re.findall(r'\(footprint\s+"([^"]+)"[\s\S]*?\(at\s+([-\d\.]+)\s+([-\d\.]+)(?:\s+([-\d\.]+))?\)(?:[\s\S]*?\(property\s+"Reference"\s+"([^"]+)")?', pcb)

for fp in fps:
    ref = fp[4]
    if ref in ['J3', 'J4', 'J5', 'J6', 'H1', 'H2', 'H3', 'H4']:
        print(f"Ref: {ref}, Footprint: {fp[0]}, X: {fp[1]}, Y: {fp[2]}, Angle: {fp[3]}")
