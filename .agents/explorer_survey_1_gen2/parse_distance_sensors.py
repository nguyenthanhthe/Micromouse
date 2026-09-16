import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
sch_path = os.path.join(ref_dir, "DistanceSensors.kicad_sch")

with open(sch_path, "r", encoding="utf-8", errors="ignore") as f:
    c = f.read()

# In KiCad 7 schematics, symbols are enclosed in (symbol ... )
# Let's extract each symbol block
sym_blocks = re.findall(r'\(symbol\s+\(lib_id\s+\"([^\"]+)\"\)(.*?)\n  \)', c, re.DOTALL)

print(f"Total symbols found in DistanceSensors: {len(sym_blocks)}")
for lib_id, body in sym_blocks:
    ref_m = re.search(r'\(property\s+\"Reference\"\s+\"([^\"]+)\"', body)
    val_m = re.search(r'\(property\s+\"Value\"\s+\"([^\"]+)\"', body)
    fp_m = re.search(r'\(property\s+\"Footprint\"\s+\"([^\"]+)\"', body)
    at_m = re.search(r'\(at\s+([0-9.-]+)\s+([0-9.-]+)', body)
    
    ref = ref_m.group(1) if ref_m else "?"
    val = val_m.group(1) if val_m else "?"
    fp = fp_m.group(1) if fp_m else "?"
    at = at_m.groups() if at_m else ("?", "?")
    
    # Filter to actual components (not power symbols)
    if not ref.startswith("#"):
        print(f"{ref:8s} | {val:15s} | pos: ({at[0]:6s}, {at[1]:6s}) | fp: {fp}")

