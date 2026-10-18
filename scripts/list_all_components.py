import os
import re

print("="*60)
print("ALL COMPONENTS ACROSS ALL SCHEMATICS:")
print("="*60)

for sf in sorted(os.listdir('hardware')):
    if sf.endswith('.kicad_sch'):
        with open(os.path.join('hardware', sf), 'r', encoding='utf-8') as f:
            t = f.read()
        # Find all (symbol ... (property "Reference" "REF") ... (property "Value" "VAL") ... (property "Footprint" "FP"))
        matches = re.finditer(r'\(symbol\s+.*?\((?:instances|property "Reference" "([^"]+)")', t, re.DOTALL)
        # Better: find all (property "Reference" "REF")
        refs = re.finditer(r'\(property "Reference" "([^"]+)".*?\(property "Value" "([^"]+)".*?\(property "Footprint" "([^"]*)"', t, re.DOTALL)
        found = []
        for m in refs:
            ref, val, fp = m.groups()
            if not ref.startswith('#'):
                found.append((ref, val, fp))
        if found:
            print(f"\n--- {sf} ({len(found)} components) ---")
            for ref, val, fp in sorted(found):
                print(f"  {ref:8s}: {val:20s} [FP: {fp}]")
