import re

with open("hardware/3dmodels/Bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Let's inspect circles in Bracket.step
circles = re.findall(r"CIRCLE\s*\(\s*'([^']*)'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", text)
placements = {}
for m in re.finditer(r"#(\d+)\s*=\s*AXIS2_PLACEMENT_3D\s*\(\s*'[^']*'\s*,\s*#(\d+)", text):
    placements[int(m.group(1))] = int(m.group(2))

points = {}
for m in re.finditer(r"#(\d+)\s*=\s*CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text):
    points[int(m.group(1))] = (float(m.group(2)), float(m.group(3)), float(m.group(4)))

print("Circles in Bracket.step:")
for name, pl_id, r in circles:
    pl = int(pl_id)
    pt_id = placements.get(pl)
    pt = points.get(pt_id)
    print(f"  Circle r={float(r):.2f} at {pt}")
