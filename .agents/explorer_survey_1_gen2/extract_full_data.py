import os
import sys
import re
import csv

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
prod_dir = os.path.join(ref_dir, "production", "Micromouse_2024-03-28_10-48-47")

print("=======================================================")
print("=== 1. BOM OVERVIEW ===")
print("=======================================================")
bom_path = os.path.join(prod_dir, "bom.csv")
if os.path.exists(bom_path):
    with open(bom_path, "r", encoding="utf-8-sig") as f:
        reader = csv.DictReader(f)
        rows = list(reader)
        print(f"BOM contains {len(rows)} entries.")
        for r in rows:
            print(f"Ref: {r.get('Reference', ''):15s} | Val: {r.get('Value', ''):20s} | Footprint: {r.get('Footprint', ''):35s} | LCSC: {r.get('LCSC', '')}")

print("\n=======================================================")
print("=== 2. HIERARCHICAL SCHEMATICS ANALYSIS ===")
print("=======================================================")
for sch_name in ["Micromouse.kicad_sch", "DistanceSensors.kicad_sch", "Microcontroller.kicad_sch", "Motors.kicad_sch", "Power.kicad_sch", "imu.kicad_sch"]:
    p = os.path.join(ref_dir, sch_name)
    if not os.path.exists(p):
        print(f"File not found: {sch_name}")
        continue
    with open(p, "r", encoding="utf-8", errors="ignore") as f:
        content = f.read()
    print(f"\n--- {sch_name} ({len(content)} bytes) ---")
    
    # Global labels
    glabels = re.findall(r'\(global_label\s+\"([^\"]+)\"', content)
    print(f"Global labels ({len(glabels)}): {sorted(list(set(glabels)))}")
    
    # Hierarchical labels
    hlabels = re.findall(r'\(hierarchical_label\s+\"([^\"]+)\"', content)
    if hlabels:
        print(f"Hierarchical labels ({len(hlabels)}): {sorted(list(set(hlabels)))}")
        
    # Text annotations
    texts = re.findall(r'\(text\s+\"([^\"]+)\"', content)
    if texts:
        print(f"Texts: {[t.strip().replace(chr(10), ' ') for t in texts]}")

