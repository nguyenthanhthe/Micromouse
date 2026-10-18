import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's extract all footprints with their bounding boxes / positions
# H1: (121.54, 70.30), H2: (139.70, 70.25) -> center = (130.62, 70.28)
# H4: (121.60, 128.21), H3: (139.68, 128.38) -> center = (130.64, 128.30)

# The motor bracket ears are at Y=70.28 (Right motor) and Y=128.30 (Left motor).
# Which direction does the motor body extend?
# Let's check where the motor connector (J7, J8) is!
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?.*?\n\s+\(property\s+"Reference"\s+"([^"]+)"', text, re.DOTALL):
    ref = m.group(5)
    fp = m.group(1)
    x = float(m.group(2))
    y = float(m.group(3))
    rot = m.group(4)
    if 'J7' in ref or 'J8' in ref or 'MOT' in ref:
        print(f"Motor connector/ref: {ref:6s} at ({x:.2f}, {y:.2f}) rot={rot} fp={fp}")

# Also find all footprints where 110 < x < 150 and 65 < y < 135
print("\nAll footprints between Y=65 and Y=135 in motor X-range (115 < X < 145):")
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?.*?\n\s+\(property\s+"Reference"\s+"([^"]+)"', text, re.DOTALL):
    ref = m.group(5)
    fp = m.group(1)
    x = float(m.group(2))
    y = float(m.group(3))
    rot = m.group(4)
    if 115 <= x <= 145 and 65 <= y <= 135:
        print(f"  {ref:10s} at ({x:6.2f}, {y:6.2f}) rot={rot} fp={fp}")
