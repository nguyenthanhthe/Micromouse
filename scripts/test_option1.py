import re
import subprocess
import uuid
from pathlib import Path

# Read original PCB
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Identify all old segments of Net-(J11-+)
# Let's inspect the lines around lines 19305-19370
lines = text.splitlines()

old_seg_lines = []
in_seg = False
cur_seg = []
for i, l in enumerate(lines):
    if '(segment' in l:
        in_seg = True
        cur_seg = [i]
    elif in_seg:
        cur_seg.append(i)
        if '(net "Net-(J11-+)")' in l:
            # this segment belongs to Net-(J11-+)
            # find end of segment
            for k in range(i, min(len(lines), i + 5)):
                if lines[k].strip() == ')':
                    cur_seg.extend(range(i+1, k+1))
                    old_seg_lines.append(list(cur_seg))
                    in_seg = False
                    break
        elif l.strip() == ')' and in_seg:
            in_seg = False

print(f"Found {len(old_seg_lines)} old segments of Net-(J11-+)")
lines_to_remove = set()
for s in old_seg_lines:
    lines_to_remove.update(s)

new_lines = [l for i, l in enumerate(lines) if i not in lines_to_remove]

# 2. Add new segments and via:
# Path on B.Cu (width 1.0mm):
# Start at J11 pin 1 (104.8675, 111.1125)
# Go to (107.0, 113.245)
# Go to (107.0, 127.3) -> Via location
# Via at (107.0, 127.3)
# On F.Cu:
# From (107.0, 127.3) to (105.58, 127.95) [Q1 pin 2] (width 0.8mm)
# From (107.0, 127.3) to (107.99, 128.92) [R21 pin 2] (width 0.4mm)

u1 = str(uuid.uuid4())
u2 = str(uuid.uuid4())
u3 = str(uuid.uuid4())
u4 = str(uuid.uuid4())
u_via = str(uuid.uuid4())

new_elements = f"""\t(segment
\t\t(start 104.8675 111.1125)
\t\t(end 107.0 113.245)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u1}")
\t)
\t(segment
\t\t(start 107.0 113.245)
\t\t(end 107.0 127.3)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u2}")
\t)
\t(via
\t\t(at 107.0 127.3)
\t\t(size 0.8)
\t\t(drill 0.4)
\t\t(layers "F.Cu" "B.Cu")
\t\t(remove_unused_layers no)
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u_via}")
\t)
\t(segment
\t\t(start 107.0 127.3)
\t\t(end 105.58 127.95)
\t\t(width 0.8)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u3}")
\t)
\t(segment
\t\t(start 107.0 127.3)
\t\t(end 107.99 128.92)
\t\t(width 0.4)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u4}")
\t)"""

# Insert before last closing paren
for idx in range(len(new_lines) - 1, -1, -1):
    if new_lines[idx].strip() == ')':
        new_lines.insert(idx, new_elements)
        break

test_file = 'hardware/Mircomouse_test_opt1.kicad_pcb'
with Path(test_file).open('w', encoding='utf-8') as f:
    f.write('\n'.join(new_lines))

print(f"Saved {test_file}")

# Run DRC
cmd = ["C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc", "--output", "drc_opt1.json", "--format", "json", test_file]
res = subprocess.run(cmd, capture_output=True, text=True)
print("DRC stdout:", res.stdout)
