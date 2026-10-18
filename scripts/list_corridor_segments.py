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

print("All segments between X in [110, 150] and Y in [60, 76]:")
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    w = float(m.group(5))
    layer = m.group(6)
    net = m.group(7)
    if (min(x1, x2) < 150 and max(x1, x2) > 110) and (min(y1, y2) < 76 and max(y1, y2) > 60):
        print(f"  {net:15s} {layer:5s} w={w:.2f}: ({x1:6.2f}, {y1:6.2f}) -> ({x2:6.2f}, {y2:6.2f})")
