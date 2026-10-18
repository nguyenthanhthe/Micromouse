import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Find all vias in box X in [103, 110], Y in [124, 131]
via_pattern = re.compile(r'\(via\s+\(at\s+([-\d.]+)\s+([-\d.]+)\)\s+\(size\s+([-\d.]+)\)\s+\(drill\s+([-\d.]+)\)\s+\(layers\s+"[^"]+"\s+"[^"]+"\)\s+\(remove_unused_layers\s+\w+\)\s+\(net\s+"([^"]+)"\)', re.DOTALL)

print("Vias in box:")
for m in via_pattern.finditer(text):
    x, y, sz, dr, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), m.group(5)
    if 103 <= x <= 110 and 124 <= y <= 132:
        print(f"  Via at ({x:.2f}, {y:.2f}) net '{net}'")

print("\nAll tracks in box:")
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, l, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    if 103 <= min(x1, x2) and max(x1, x2) <= 110 and 124 <= min(y1, y2) and max(y1, y2) <= 132:
        print(f"  {l:4s} w={w} net='{net:15s}' | ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
