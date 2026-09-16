import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
pcb_path = os.path.join(ref_dir, "Micromouse.kicad_pcb")

with open(pcb_path, "r", encoding="utf-8", errors="ignore") as f:
    c = f.read()

# Find footprints with their 3D models
fp_blocks = re.findall(r'\(footprint\s+\"([^\"]+)\"\s+\(layer\s+\"([^\"]+)\"(.*?)\n  \)', c, re.DOTALL)

for fp_name, layer, body in fp_blocks:
    ref_m = re.search(r'\(fp_text\s+reference\s+\"([^\"]+)\"', body)
    ref = ref_m.group(1) if ref_m else "?"
    if ref in ["J601", "J602", "J302", "IC501", "H201", "H202", "H203", "H204", "H401", "H402", "H403", "H404", "J201", "IC302", "U401", "U202"]:
        at_m = re.search(r'\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\)', body)
        models = re.findall(r'\(model\s+\"([^\"]+)\"', body)
        pos = at_m.groups() if at_m else ("?", "?", "?")
        print(f"=== {ref} ({fp_name}) ===")
        print(f"  Layer: {layer}, Pos: {pos}")
        if models:
            print(f"  Models: {models}")

