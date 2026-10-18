import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    if not ref_m:
        continue
    ref = ref_m.group(1)
    if ref in ['J11', 'Q1', 'SW1', 'R16', 'R20']:
        print(f"\n=== Footprint {ref} ===")
        pads = re.findall(r'\(pad\s+"([^"]+)".*?\(net\s+"([^"]+)"\)', c, re.DOTALL)
        for p in pads:
            print(f"  Pin {p[0]}: Net '{p[1]}'")
