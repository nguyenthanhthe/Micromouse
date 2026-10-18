import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Find J12
idx = text.find('"J12"')
if idx != -1:
    start = text.rfind('(footprint', 0, idx)
    end = text.find('\n\t)', idx)
    print("=== J12 Footprint ===")
    print(text[start:end+3])

# Check segment around (155.2, 126.3)
print("\n=== Segments near (155.2, 126.3) ===")
for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
    x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    if (abs(x1 - 155.2) < 5 or abs(x2 - 155.2) < 5) and (abs(y1 - 126.3) < 5 or abs(y2 - 126.3) < 5):
        print(f"Segment net={net} layer={lay} w={w} from ({x1},{y1}) to ({x2},{y2})")
