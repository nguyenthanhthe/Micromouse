import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's inspect U1 in detail
for c in text.split('(footprint '):
    if '(property "Reference" "U1"' in c:
        print("=== U1 FOOTPRINT HEADER ===")
        print(c[:500])
        # Find all pads
        pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c)
        print(f"Total pads: {len(pads)}")
        for p in pads:
            print(f"  Pad {p[0]}: at ({p[1]}, {p[2]})")
