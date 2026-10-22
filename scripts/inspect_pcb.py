import re

with open("hardware/Mircomouse.kicad_pcb", "r", encoding="utf-8") as f:
    text = f.read()

# Find footprints
fp_matches = re.finditer(r'\(footprint\s+"([^"]+)"(?:\s+\(layer\s+"([^"]+)"\))?[\s\S]*?\n\t\)', text)
for m in fp_matches:
    fp_text = m.group(0)
    fp_name = m.group(1)
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp_text)
    val_m = re.search(r'\(property\s+"Value"\s+"([^"]+)"', fp_text)
    at_m = re.search(r'\(at\s+([-\d\.]+)\s+([-\d\.]+)', fp_text)
    models = re.findall(r'\(model\s+"([^"]+)"[\s\S]*?\(offset\s+\(xyz\s+([-\d\.]+)\s+([-\d\.]+)\s+([-\d\.]+)\)', fp_text)
    
    ref = ref_m.group(1) if ref_m else "?"
    val = val_m.group(1) if val_m else "?"
    at_x = at_m.group(1) if at_m else "?"
    at_y = at_m.group(2) if at_m else "?"
    
    if "H" in ref or "N20" in val or "Mount" in fp_name or models:
        print(f"Ref: {ref}, Val: {val}, Footprint: {fp_name}, Pos: ({at_x}, {at_y})")
        for mod in models:
            print(f"   Model: {mod[0]} offset: ({mod[1]}, {mod[2]}, {mod[3]})")
