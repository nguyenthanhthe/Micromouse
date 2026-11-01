import re
import subprocess
from pathlib import Path

# Let's write a script to replace the Net-(J11-+) segments with a wide, clean 0.8mm route
# Let's read the original board
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Original segments of Net-(J11-+)
# Let's inspect them
old_segs = re.findall(r'\(segment\s+\(start\s+[-\d.]+\s+[-\d.]+\)\s+\(end\s+[-\d.]+\s+[-\d.]+\)\s+\(width\s+[-\d.]+\)\s+\(layer\s+"F\.Cu"\)\s+\(net\s+"Net-\(J11-\+\)"\)[^\)]*?\)', text)
print(f"Found {len(old_segs)} old segments of Net-(J11-+)")

# Let's define the new clean 0.8mm path:
# J11 pin 1 is at (104.87, 111.11)
# Q1 pin 2 is at (105.58, 127.95)
# R21 pin 2 is at (107.99, 129.75)
# Let's route 0.8mm path from J11 to a junction near (107.5, 128.0), branching to Q1 pin 2 (0.8mm) and R21 pin 2 (0.3mm)

new_path_08 = [
    ((104.87, 111.11), (107.0, 111.11)),
    ((107.0, 111.11), (111.0, 115.11)),
    ((111.0, 115.11), (115.2, 115.11)),
    ((115.2, 115.11), (115.2, 124.5)),
    ((115.2, 124.5), (111.5, 128.2)),
    ((111.5, 128.2), (107.5, 128.2)),
    ((107.5, 128.2), (105.58, 127.95)), # to Q1 pin 2
]

# Branch to R21 pin 2:
branch_r21 = [
    ((107.5, 128.2), (107.99, 128.92))
]

import uuid

new_seg_strs = []
for p1, p2 in new_path_08:
    u = str(uuid.uuid4())
    s = f"""\t(segment
\t\t(start {p1[0]} {p1[1]})
\t\t(end {p2[0]} {p2[1]})
\t\t(width 0.8)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u}")
\t)"""
    new_seg_strs.append(s)

for p1, p2 in branch_r21:
    u = str(uuid.uuid4())
    s = f"""\t(segment
\t\t(start {p1[0]} {p1[1]})
\t\t(end {p2[0]} {p2[1]})
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u}")
\t)"""
    new_seg_strs.append(s)

# Replace in text: remove old segments, insert new
text_new = text
for os in old_segs:
    text_new = text_new.replace(os, "")

# Insert new segments before the last closing paren
idx = text_new.rfind(')')
text_new = text_new[:idx] + '\n'.join(new_seg_strs) + '\n)\n'

with Path('hardware/Mircomouse_test_reroute.kicad_pcb').open('w', encoding='utf-8') as f:
    f.write(text_new)

print("Saved hardware/Mircomouse_test_reroute.kicad_pcb")

# Run DRC
cmd = ["C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc", "--output", "drc_reroute.json", "--format", "json", "hardware/Mircomouse_test_reroute.kicad_pcb"]
res = subprocess.run(cmd, capture_output=True, text=True)
print("DRC output:")
print(res.stdout)
