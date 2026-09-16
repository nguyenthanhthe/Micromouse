import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
pcb_path = os.path.join(ref_dir, "Micromouse.kicad_pcb")

with open(pcb_path, "r", encoding="utf-8", errors="ignore") as f:
    c = f.read()

# Let's find all footprints in pcb
# (footprint "..." ... (at X Y [rot]) ... (fp_text reference "..." ...)
fps = re.findall(r'\(footprint\s+\"([^\"]+)\"\s+\(layer\s+\"([^\"]+)\"\).*?\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\).*?\(fp_text\s+reference\s+\"([^\"]+)\"', c, re.DOTALL)

print(f"Total footprints in PCB: {len(fps)}")

# Print all footprints near Y between 80 and 125, X between 140 and 225
print("\n--- Components in Lower Board Section (Y: 80 to 120, X: 150 to 220) ---")
for fp_name, layer, x_str, y_str, rot, ref in fps:
    x = float(x_str)
    y = float(y_str)
    if 80 <= y <= 125 and 150 <= x <= 220:
        print(f"  {ref:8s} | layer={layer:6s} | pos=({x:6.2f}, {y:6.2f}) | {fp_name}")

# Check through-hole pads in that area
# Let's search for footprints with type through_hole or pads with type thru_hole
print("\n--- Searching for Through-Hole (THT) pins/pads in this area ---")
fp_blocks = re.findall(r'\(footprint\s+\"([^\"]+)\"\s+\(layer\s+\"([^\"]+)\"(.*?)\n  \)', c, re.DOTALL)
for fp_name, layer, body in fp_blocks:
    ref_m = re.search(r'\(fp_text\s+reference\s+\"([^\"]+)\"', body)
    ref = ref_m.group(1) if ref_m else "?"
    at_m = re.search(r'\(at\s+([0-9.-]+)\s+([0-9.-]+)', body)
    if at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        # check if footprint has thru_hole pad
        if "(pad " in body and "thru_hole" in body:
            if 70 <= y <= 125 and 140 <= x <= 230:
                print(f"  THT Footprint: {ref:8s} | layer={layer:6s} | pos=({x:6.2f}, {y:6.2f}) | {fp_name}")

