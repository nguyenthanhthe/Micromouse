import re

with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

for m in re.finditer(r'\(global_label\s+"([^"]+)"[\s\S]*?\(at\s+([-0-9\.]+)\s+([-0-9\.]+)\s+[-0-9\.]+\)', text):
    lbl, x, y = m.group(1), float(m.group(2)), float(m.group(3))
    if 130 <= y <= 145 and 200 <= x <= 220:
        print(f"Label '{lbl}' at ({x}, {y})")
