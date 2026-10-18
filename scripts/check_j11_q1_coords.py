import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Find J11 Pin 1 global position
# J11 is at (104.8675, 111.1125), Pin 1 is at (0, 0) relative -> (104.8675, 111.1125)
# Q1 is at (104.64, 128.9, 180), Pin 2 is at (-0.9375, 0.95, 180) relative
# Let's verify pad positions
for c in text.split('(footprint '):
    if '(property "Reference" "J11"' in c:
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)', c)
        print(f"J11 at ({at_m.group(1)}, {at_m.group(2)})")
    if '(property "Reference" "Q1"' in c:
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)', c)
        print(f"Q1 at ({at_m.group(1)}, {at_m.group(2)})")
    if '(property "Reference" "R2"' in c:
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)', c)
        print(f"R2 at ({at_m.group(1)}, {at_m.group(2)})")
