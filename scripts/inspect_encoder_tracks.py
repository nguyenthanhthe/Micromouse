import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# J7 pads:
# Pad 1: (120.65, 110.10)
# Pad 2: (118.65, 110.10)
# Pad 3: (116.65, 110.10)
# Pad 4: (114.65, 110.10)
# Pad 5: (112.65, 110.10)
# Pad 6: (110.65, 110.10)

# J8 pads:
# Pad 1: (120.14, 81.71)
# Pad 2: (118.14, 81.71)
# Pad 3: (116.14, 81.71)
# Pad 4: (114.14, 81.71)
# Pad 5: (112.14, 81.71)
# Pad 6: (110.14, 81.71)

for name, x, y in [
    ('J7_1', 120.65, 110.10), ('J7_2', 118.65, 110.10), ('J7_3', 116.65, 110.10),
    ('J7_4', 114.65, 110.10), ('J7_5', 112.65, 110.10), ('J7_6', 110.65, 110.10),
    ('J8_1', 120.14, 81.71),  ('J8_2', 118.14, 81.71),  ('J8_3', 116.14, 81.71),
    ('J8_4', 114.14, 81.71),  ('J8_5', 112.14, 81.71),  ('J8_6', 110.14, 81.71),
]:
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
        if (abs(x1 - x) < 0.1 and abs(y1 - y) < 0.1) or (abs(x2 - x) < 0.1 and abs(y2 - y) < 0.1):
            print(f"{name} ({net}) -> ({x1},{y1}) to ({x2},{y2}) w={w} lay={lay}")
