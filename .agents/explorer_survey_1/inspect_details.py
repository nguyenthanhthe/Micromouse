import os
import re

def inspect_file(path, label):
    print("=" * 70)
    print(f"INSPECTING: {label} ({os.path.basename(path)})")
    with open(path, "r", encoding="utf-8", errors="ignore") as f:
        content = f.read()

    # Texts
    texts = re.findall(r'\(text\s+\"([^\"]+)\"', content)
    print("\n--- TEXT LABELS / NOTES ---")
    for t in texts:
        print(" ", repr(t))

    # Global labels
    glabels = sorted(list(set(re.findall(r'\(global_label\s+\"([^\"]+)\"', content))))
    print("\n--- GLOBAL LABELS ---")
    for g in glabels:
        print(" ", g)

    # Hierarchical labels
    hlabels = sorted(list(set(re.findall(r'\(hierarchical_label\s+\"([^\"]+)\"', content))))
    if hlabels:
        print("\n--- HIERARCHICAL LABELS ---")
        for h in hlabels:
            print(" ", h)

    # Symbols with properties
    # Let's find each symbol block
    # KiCad v6/v7 symbol format: (symbol (lib_id "...") ... (property "Reference" "...") (property "Value" "...") (property "Footprint" "..."))
    symbol_blocks = re.findall(r'\(symbol\s+\(lib_id\s+\"[^\"]+\"\)(.*?)\n  \)', content, re.DOTALL)
    print(f"\n--- COMPONENTS / SYMBOLS ({len(symbol_blocks)}) ---")
    comps = []
    for sb in symbol_blocks:
        ref_m = re.search(r'\(property\s+\"Reference\"\s+\"([^\"]+)\"', sb)
        val_m = re.search(r'\(property\s+\"Value\"\s+\"([^\"]+)\"', sb)
        fp_m = re.search(r'\(property\s+\"Footprint\"\s+\"([^\"]*)\"', sb)
        ref = ref_m.group(1) if ref_m else "?"
        val = val_m.group(1) if val_m else "?"
        fp = fp_m.group(1) if fp_m else ""
        if not ref.startswith("#"):
            comps.append((ref, val, fp, sb))
    
    comps.sort(key=lambda x: x[0])
    for ref, val, fp, sb in comps:
        print(f"  {ref:8s}: {val:25s} | Footprint: {fp}")

inspect_file(r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\DistanceSensors.kicad_sch", "DISTANCE SENSORS")
inspect_file(r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\Power.kicad_sch", "POWER")
