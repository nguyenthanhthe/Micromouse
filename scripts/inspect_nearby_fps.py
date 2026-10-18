import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Find footprints near (121.54, 70.30) and (139.70, 70.25)
idx = 0
footprints = []
while True:
    pos = content.find('(footprint ', idx)
    if pos == -1:
        break
    depth = 0
    end_pos = pos
    for j in range(pos, len(content)):
        if content[j] == '(':
            depth += 1
        elif content[j] == ')':
            depth -= 1
            if depth == 0:
                end_pos = j + 1
                break
    footprints.append(content[pos:end_pos])
    idx = end_pos

print(f"Total footprints: {len(footprints)}")

targets = [('H1', 121.54, 70.30), ('H2', 139.70, 70.25)]

for name, hx, hy in targets:
    print(f"\n--- Footprints near {name} ({hx}, {hy}) within 15mm ---")
    for fp in footprints:
        ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
        val_m = re.search(r'\(property\s+"Value"\s+"([^"]+)"', fp)
        pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
        if not ref_m or not pos_m:
            continue
        ref = ref_m.group(1)
        val = val_m.group(1) if val_m else ""
        fx = float(pos_m.group(1))
        fy = float(pos_m.group(2))
        d = math.hypot(fx - hx, fy - hy)
        if d < 15.0 and ref not in ['H1', 'H2', 'H3', 'H4']:
            print(f"  {ref:6s} ({val:15s}) at ({fx:6.2f}, {fy:6.2f}) dist={d:5.2f}mm")
