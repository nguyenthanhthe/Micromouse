import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's find 3D models assigned in footprints
fps = text.split('(footprint ')
for c in fps[1:]:
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    if not ref_m:
        continue
    ref = ref_m.group(1)
    if any(k in ref for k in ['U1', 'H1', 'H2', 'H3', 'H4', 'SENS1', 'SENS2', 'J2', 'J7', 'J8']):
        # Find model 3d
        models = re.findall(r'\(model\s+"([^"]+)".*?\(at\s+\(xyz\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)\).*?\(offset\s+\(xyz\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)\)', c, re.DOTALL)
        if not models:
            models = re.findall(r'\(model\s+"([^"]+)"', c)
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
        at_str = at_m.groups() if at_m else None
        print(f"Ref: {ref:6s} at {at_str}")
        for m in models:
            print(f"   Model: {m}")
