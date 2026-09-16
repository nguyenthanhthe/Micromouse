import os
import re

sch_files = [
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\Micromouse.kicad_sch",
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\DistanceSensors.kicad_sch",
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\Power.kicad_sch",
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\Microcontroller.kicad_sch",
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\Motors.kicad_sch",
    r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\imu.kicad_sch",
]

for sf in sch_files:
    print("=" * 60)
    print("FILE:", os.path.basename(sf))
    if not os.path.exists(sf):
        print("NOT FOUND")
        continue
    with open(sf, "r", encoding="utf-8", errors="ignore") as f:
        content = f.read()
    
    # Extract text notes
    texts = re.findall(r'\(text\s+\"([^\"]+)\"', content)
    if texts:
        print("--- TEXT LABELS / NOTES ---")
        for t in texts:
            print(" ", repr(t))
            
    # Extract global labels
    glabels = re.findall(r'\(global_label\s+\"([^\"]+)\"', content)
    if glabels:
        print("--- GLOBAL LABELS ---")
        print(" ", sorted(list(set(glabels))))
        
    # Extract hierarchical labels
    hlabels = re.findall(r'\(hierarchical_label\s+\"([^\"]+)\"', content)
    if hlabels:
        print("--- HIERARCHICAL LABELS ---")
        print(" ", sorted(list(set(hlabels))))

    # Extract sheets
    sheets = re.findall(r'\(sheet\s+\(at[^)]+\)\s+\(size[^)]+\)[^(]*\(stroke[^)]+\)[^(]*\(fill[^)]+\)[^(]*\(uuid[^)]+\)[^(]*\(property\s+\"Sheetname\"\s+\"([^\"]+)\"[^(]*\(property\s+\"Sheetfile\"\s+\"([^\"]+)\"', content)
    if sheets:
        print("--- SHEETS ---")
        for s in sheets:
            print(" ", s)
            
    # Extract symbols
    symbols = re.findall(r'\(symbol\s+\(lib_id\s+\"([^\"]+)\"\).*?\(property\s+\"Reference\"\s+\"([^\"]+)\".*?\(property\s+\"Value\"\s+\"([^\"]+)\".*?\(property\s+\"Footprint\"\s+\"([^\"]*)\"', content, re.DOTALL)
    print(f"--- SYMBOLS ({len(symbols)} found) ---")
    for lib_id, ref, val, fp in sorted(symbols, key=lambda x: x[1]):
        if not ref.startswith("#"):
            print(f"  {ref:8s}: {val:20s} (lib: {lib_id}, fp: {fp})")
