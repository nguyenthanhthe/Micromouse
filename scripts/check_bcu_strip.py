import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

seg_re = re.compile(
    r'\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

print("Segments on B.Cu in X in [110, 155], Y in [65, 75]:")
count = 0
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    layer = m.group(6)
    net = m.group(7)
    w = float(m.group(5))
    if layer == 'B.Cu' and (min(x1, x2) < 155 and max(x1, x2) > 110) and (min(y1, y2) < 75 and max(y1, y2) > 65):
        print(f"  {net:15s} B.Cu w={w:.2f}: ({x1:6.2f}, {y1:6.2f}) -> ({x2:6.2f}, {y2:6.2f})")
        count += 1
if count == 0:
    print("  ZERO traces on B.Cu in this area! Completely open ground pour!")
