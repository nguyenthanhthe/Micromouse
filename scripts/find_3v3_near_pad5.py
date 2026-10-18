import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

print("--- Segments of +3V3 near J7 Pad 5 (112.65, 110.10) ---")
for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"\+3V3"\)', text):
    x1, y1, x2, y2, w, lay = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6)
    if abs(x1 - 112.65) < 8 and abs(y1 - 110.10) < 8:
        print(f"  ({x1},{y1}) -> ({x2},{y2}) lay={lay} w={w}")

print("\n--- Segments of +3V3 near J8 Pad 5 (112.14, 81.71) ---")
for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"\+3V3"\)', text):
    x1, y1, x2, y2, w, lay = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6)
    if abs(x1 - 112.14) < 8 and abs(y1 - 81.71) < 8:
        print(f"  ({x1},{y1}) -> ({x2},{y2}) lay={lay} w={w}")
