with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find wires and labels in 03_Motor_Drive around J7 (X ~ 241.3, Y ~ 63.5) and J8 (X ~ 241.3, Y ~ 139.7)
print("=== Labels near J7 (241.3, 63.5) ===")
for m in re.finditer(r'\(global_label\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)', text, re.DOTALL):
    lbl, x, y = m.group(1), float(m.group(2)), float(m.group(3))
    if 210 <= x <= 260 and 40 <= y <= 85:
        print(f"  {lbl:15s} at ({x:.2f}, {y:.2f})")

print("\n=== Labels near J8 (241.3, 139.7) ===")
for m in re.finditer(r'\(global_label\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)', text, re.DOTALL):
    lbl, x, y = m.group(1), float(m.group(2)), float(m.group(3))
    if 210 <= x <= 260 and 120 <= y <= 165:
        print(f"  {lbl:15s} at ({x:.2f}, {y:.2f})")
