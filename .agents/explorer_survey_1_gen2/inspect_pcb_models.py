import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
pcb_path = os.path.join(ref_dir, "Micromouse.kicad_pcb")

with open(pcb_path, "r", encoding="utf-8", errors="ignore") as f:
    c = f.read()

# Search for any graphic lines, drawings, text, or 3D models near the battery area
print("=== Search for 'batt' or 'lipo' in PCB ===")
for m in re.finditer(r'.{0,50}(?:batt|lipo).{0,50}', c, re.I):
    print(m.group(0).replace('\n', ' '))

# Search for 3D models referenced in PCB
models = re.findall(r'\(model\s+\"([^\"]+)\"', c)
print(f"\n=== 3D Models in PCB ({len(models)}) ===")
for m in set(models):
    print("  ", m)

