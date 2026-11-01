import re
import subprocess
import uuid
import json
from pathlib import Path

def test_route(name, elements_str):
    with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
        text = f.read()

    lines = text.splitlines()

    # Remove all old segments of Net-(J11-+)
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

    lines_to_remove = set()
    for s in old_seg_lines:
        lines_to_remove.update(s)

    new_lines = [l for i, l in enumerate(lines) if i not in lines_to_remove]

    for idx in range(len(new_lines) - 1, -1, -1):
        if new_lines[idx].strip() == ')':
            new_lines.insert(idx, elements_str)
            break

    test_file = f'hardware/Mircomouse_test_{name}.kicad_pcb'
    with Path(test_file).open('w', encoding='utf-8') as f:
        f.write('\n'.join(new_lines))

    report_file = f'drc_{name}.json'
    cmd = [
        "C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc",
        "--refill-zones", "--save-board",
        "--output", report_file,
        "--format", "json",
        test_file
    ]
    res = subprocess.run(cmd, capture_output=True, text=True)

    with open(report_file, 'r', encoding='utf-8') as f:
        d = json.load(f)

    unconnected = d.get('unconnected_items', [])
    violations = [v for v in d.get('violations', []) if v.get('type') in ['clearance', 'shorting_items', 'tracks_crossing']]
    print(f"[{name}] Unconnected: {len(unconnected)}, Critical violations: {len(violations)}")
    for u in unconnected:
        print(f"   Unconnected: {u.get('description')} items={[i.get('description') for i in u.get('items', [])]}")
    for v in violations:
        print(f"   Violation: [{v.get('type')}] {v.get('description')}")
    return len(unconnected) == 0 and len(violations) == 0

# Option A: Power via at (105.58, 126.2), B.Cu 1.0mm from J11 Pin 1 (104.8675, 111.1125).
# From via (105.58, 126.2) on F.Cu:
# 1) to Q1 Pin 2 (105.5775, 127.95) with width 0.8mm
# 2) to R21 Pin 2: via on B.Cu to a second small via near R21 Pin 2, OR
# on F.Cu: via (105.58, 126.2) -> (109.5, 126.2) -> (109.5, 129.745) -> (107.99, 129.745) with width 0.3mm!
# Let's check path on F.Cu: (105.58, 126.2) is NORTH of Q1 Pin 2 (127.95) and NORTH of R21 Pin 1 (128.095)!
# So from (105.58, 126.2) heading East at Y=126.2 to X=109.5 is entirely CLEAR of R21 and Net-(Q1-G)!
# Then at X=109.5, turning South to Y=129.745 (passing R21 on the East at X=109.5 > 108.5)!
# Then West from (109.5, 129.745) directly into R21 Pin 2 at (107.99, 129.745)!

u1, u2, u3, u4, u5, u6, u7, uv1 = [str(uuid.uuid4()) for _ in range(8)]

opt_a = f"""\t(segment
\t\t(start 104.8675 111.1125)
\t\t(end 107.0 113.245)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u1}")
\t)
\t(segment
\t\t(start 107.0 113.245)
\t\t(end 107.0 124.78)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u2}")
\t)
\t(segment
\t\t(start 107.0 124.78)
\t\t(end 105.58 126.2)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u3}")
\t)
\t(via
\t\t(at 105.58 126.2)
\t\t(size 0.8)
\t\t(drill 0.4)
\t\t(layers "F.Cu" "B.Cu")
\t\t(remove_unused_layers no)
\t\t(net "Net-(J11-+)")
\t\t(uuid "{uv1}")
\t)
\t(segment
\t\t(start 105.58 126.2)
\t\t(end 105.5775 127.95)
\t\t(width 0.8)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u4}")
\t)
\t(segment
\t\t(start 105.58 126.2)
\t\t(end 109.5 126.2)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u5}")
\t)
\t(segment
\t\t(start 109.5 126.2)
\t\t(end 109.5 129.745)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u6}")
\t)
\t(segment
\t\t(start 109.5 129.745)
\t\t(end 107.99 129.745)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u7}")
\t)"""

test_route("option_a", opt_a)
