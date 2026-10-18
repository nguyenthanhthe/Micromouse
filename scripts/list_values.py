import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    t = f.read()

for c in t.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    val_m = re.search(r'\(property\s+"Value"\s+"([^"]+)"', c)
    if ref_m and val_m:
        ref = ref_m.group(1)
        val = val_m.group(1)
        if any(ref.startswith(k) for k in ['R', 'C', 'LED', 'Q', 'SW', 'D']):
            print(f"{ref:6s}: {val}")
