import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

print("Footprints in battery path area:")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        if 100 <= x <= 118 and 108 <= y <= 136:
            print(f"  {ref_m.group(1):8s} at ({x:.2f}, {y:.2f})")
