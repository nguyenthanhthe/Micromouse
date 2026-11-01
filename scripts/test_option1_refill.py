import re
import subprocess
import uuid
import json
from pathlib import Path

# Read original PCB
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

lines = text.splitlines()

# Identify all old segments of Net-(J11-+)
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
u1 = str(uuid.uuid4())
u2 = str(uuid.uuid4())
u3 = str(uuid.uuid4())
u4 = str(uuid.uuid4())
u_via = str(uuid.uuid4())

# Coordinates:
# J11 pin 1: (104.8675, 111.1125)
# Via: (107.0, 127.5)
# Q1 pin 2: (105.5775, 127.95)
# R21 pin 2: (107.99, 129.745)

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
\t\t(end 107.0 127.5)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u2}")
\t)
\t(via
\t\t(at 107.0 127.5)
\t\t(size 0.8)
\t\t(drill 0.4)
\t\t(layers "F.Cu" "B.Cu")
\t\t(remove_unused_layers no)
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u_via}")
\t)
\t(segment
\t\t(start 107.0 127.5)
\t\t(end 105.5775 127.95)
\t\t(width 0.8)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u3}")
\t)
\t(segment
\t\t(start 107.0 127.5)
\t\t(end 107.99 129.745)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u4}")
\t)"""

for idx in range(len(new_lines) - 1, -1, -1):
    if new_lines[idx].strip() == ')':
        new_lines.insert(idx, new_elements)
        break

test_file = 'hardware/Mircomouse_test_opt1.kicad_pcb'
with Path(test_file).open('w', encoding='utf-8') as f:
    f.write('\n'.join(new_lines))

print(f"Saved {test_file}")

# Run DRC with --refill-zones and --save-board
cmd = [
    "C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc",
    "--refill-zones", "--save-board",
    "--output", "drc_opt1.json",
    "--format", "json",
    test_file
]
res = subprocess.run(cmd, capture_output=True, text=True)
print("DRC output:")
print(res.stdout)

with open('drc_opt1.json', 'r', encoding='utf-8') as f:
    d = json.load(f)

unconnected = d.get('unconnected_items', [])
print(f"Unconnected items: {len(unconnected)}")
for u in unconnected:
    print("  ", u.get('description'), [i.get('description') for i in u.get('items', [])])

violations = d.get('violations', [])
print(f"Total violations: {len(violations)}")
from collections import Counter
c = Counter([v.get('type') for v in violations])
for k, v in c.items():
    print(f"  {k}: {v}")
