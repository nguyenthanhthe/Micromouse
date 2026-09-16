import os
import sys
import csv

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
prod_dir = os.path.join(ref_dir, "production", "Micromouse_2024-03-28_10-48-47")

print("==================================================")
print("=== 5xx COMPONENTS IN positions.csv ===")
print("==================================================")
with open(os.path.join(prod_dir, "positions.csv"), "r", encoding="utf-8-sig") as f:
    reader = csv.DictReader(f)
    for r in reader:
        ref = r.get("Designator", "")
        if any(ref.startswith(prefix) for prefix in ["D5", "Q5", "R5", "C5", "IC5"]):
            val = r.get("Val", "")
            pkg = r.get("Package", "")
            mid_x = r.get("Mid X", "")
            mid_y = r.get("Mid Y", "")
            layer = r.get("Layer", "")
            print(f"  {ref:8s} | Val: {val:15s} | Pkg: {pkg:30s} | Pos: ({mid_x:7s}, {mid_y:7s}) | Layer: {layer}")

print("\n==================================================")
print("=== BATTERY BAY & SURROUNDING COMPONENTS ===")
print("==================================================")
# Battery holes are H201-H204
# Let's inspect positions of H201, H202, H203, H204, and all components near them
with open(os.path.join(prod_dir, "positions.csv"), "r", encoding="utf-8-sig") as f:
    reader = csv.DictReader(f)
    comps = list(reader)

for r in comps:
    ref = r.get("Designator", "")
    if ref.startswith("H") or ref.startswith("J201"):
        print(f"  {ref:8s} | Val: {r.get('Val', ''):15s} | Pkg: {r.get('Package', ''):30s} | Pos: ({r.get('Mid X', ''):7s}, {r.get('Mid Y', ''):7s}) | Layer: {r.get('Layer', '')}")

