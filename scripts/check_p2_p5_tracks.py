import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check tracks at (118.65, 110.10) (Pad 2 of J7)
# and (112.65, 110.10) (Pad 5 of J7)
# and (118.14, 81.71) (Pad 2 of J8)
# and (112.14, 81.71) (Pad 5 of J8)

for name, x, y in [('J7_P2', 118.65, 110.10), ('J7_P5', 112.65, 110.10),
                   ('J8_P2', 118.14, 81.71),  ('J8_P5', 112.14, 81.71)]:
    print(f"\n--- Tracks at {name} ({x}, {y}) ---")
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
        if (abs(x1 - x) < 0.2 and abs(y1 - y) < 0.2) or (abs(x2 - x) < 0.2 and abs(y2 - y) < 0.2):
            print(f"  net={net} w={w} lay={lay}: ({x1},{y1}) -> ({x2},{y2})")
