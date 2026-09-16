import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
with open(os.path.join(ref_dir, "Power.kicad_sch"), "r", encoding="utf-8", errors="ignore") as f:
    c = f.read()

for ref in ["H201", "H202", "H203", "H204"]:
    m = re.search(r'\(symbol\s+\(lib_id\s+\"[^\"]+\"\).*?\(property\s+\"Reference\"\s+\"' + ref + r'\".*?\n  \)', c, re.DOTALL)
    if m:
        print(f"=== {ref} in Power.kicad_sch ===")
        print(m.group(0))

