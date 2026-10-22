import re

with open("hardware/Mircomouse.kicad_pcb", "r", errors="ignore") as f:
    text = f.read()

# Let's find Edge.Cuts lines near x in [110, 150] and y in [60, 80] (Right wheel) and y in [120, 140] (Left wheel)
# H1: (121.54, 70.30), H2: (139.70, 70.25) -> center X = 130.62, Y = 70.28
# H4: (121.60, 128.21), H3: (139.68, 128.38) -> center X = 130.64, Y = 128.30

# Motor shaft location in 3D:
# In H4:
# Roda 34 mm.STEP: offset = (9, -8.5, 11)
# N20 motor: offset = (9, 5.5, 11), rotate = (0, 0, 90)
# Notice: H4 is at (121.6, 128.21)
# With offset (9, -8.5), wheel center is at:
# X = 121.6 + 9 = 130.6
# Y = 128.21 + (-8.5) = 119.71 (or depending on rotation)

# Let's inspect the Edge.Cuts lines forming the wheel slots!
edge_lines = re.findall(r"\(gr_line\s+\(start\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(end\s+([-\d\.]+)\s+([-\d\.]+)\)[\s\S]*?\(layer\s+\"Edge\.Cuts\"\)", text)
print(f"Total Edge.Cuts lines: {len(edge_lines)}")
wheel_cuts = []
for x1, y1, x2, y2 in edge_lines:
    x1, y1, x2, y2 = float(x1), float(y1), float(x2), float(y2)
    if (100 <= x1 <= 160 or 100 <= x2 <= 160) and ((50 <= y1 <= 85 or 50 <= y2 <= 85) or (115 <= y1 <= 150 or 115 <= y2 <= 150)):
        wheel_cuts.append(((x1, y1), (x2, y2)))

print(f"Wheel cutout lines: {len(wheel_cuts)}")
for seg in wheel_cuts:
    print(seg)
