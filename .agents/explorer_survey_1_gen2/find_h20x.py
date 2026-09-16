import os
import sys

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
with open(os.path.join(ref_dir, "Power.kicad_sch"), "r", encoding="utf-8", errors="ignore") as f:
    lines = f.readlines()

for i, line in enumerate(lines):
    for h in ["H201", "H202", "H203", "H204"]:
        if h in line:
            start = max(0, i - 15)
            end = min(len(lines), i + 20)
            print(f"=== Found {h} at line {i+1} ===")
            for j in range(start, end):
                print(f"{j+1:4d}: {lines[j].rstrip()}")
            break

