import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

fps = text.split('(footprint ')
for c in fps:
    if '(property "Reference" "H1"' in c or '(property "Reference" "H4"' in c:
        ref = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c).group(1)
        print(f"=== Footprint {ref} ===")
        models = re.findall(r'\(model\s+"([^"]+)".*?\(offset\s+\(xyz\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)\).*?\(scale\s+\(xyz\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)\).*?\(rotate\s+\(xyz\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)\)\)', c, re.DOTALL)
        for m in models:
            print(f"Model: {m[0]}")
            print(f"  Offset: ({m[1]}, {m[2]}, {m[3]})")
            print(f"  Scale:  ({m[4]}, {m[5]}, {m[6]})")
            print(f"  Rotate: ({m[7]}, {m[8]}, {m[9]})")
