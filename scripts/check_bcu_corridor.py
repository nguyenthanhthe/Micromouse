with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# Check board edge at Y in [110, 130]
print("Edge cuts near Y in [110, 130]:")
for m in re.finditer(r'\(gr_line\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\).*?\(layer\s+"Edge\.Cuts"\)', text):
    x1, y1, x2, y2 = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4))
    if 105 <= y1 <= 135 or 105 <= y2 <= 135:
        print(f"  Line: ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")

# Check layer B.Cu (bottom layer) between J11 and Q1
print("\nTracks on B.Cu near X in [100, 115], Y in [110, 130]:")
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"B\.Cu"\)\s+\(net\s+"([^"]+)"\)\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6)
    if (100 <= x1 <= 115 and 110 <= y1 <= 130) or (100 <= x2 <= 115 and 110 <= y2 <= 130):
        print(f"  B.Cu: {net:15s} (w={w}): ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
