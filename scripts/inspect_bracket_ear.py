# In check_z.py, for Bracket.step:
# Unique Z coords: [0.0, 1.0, 1.5, 3.0, 3.75, 4.0, 5.0, 5.5, 7.5, 9.5, 10.0, 11.0]
# Notice Z starts at 0.0.
# At x = 9.0, y = -1.5 (mounting hole):
# Circle r=1.00 at (9.0, -1.5, 0.0)
# Circle r=1.00 at (9.0, -1.5, 1.0)
# Wait, is the flange thickness 1.0 mm, or does the screw go through more, or through a recess/slot?
# Let's inspect Bracket.step around x=9, y=-1.5 and x=-9, y=-1.5

with open("hardware/3dmodels/Bracket.step", "r", errors="ignore") as f:
    text = f.read()

import re

# find points near x=9, y=-1.5
pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
ear_pts = []
for p in pts:
    x, y, z = float(p[0]), float(p[1]), float(p[2])
    if abs(x - 9.0) < 3.0 and abs(y - (-1.5)) < 3.0:
        ear_pts.append((x, y, z))

print(f"Points near mounting hole (9, -1.5): {len(ear_pts)}")
z_ear = sorted(list(set(round(p[2], 3) for p in ear_pts)))
print("Z values near mounting hole:", z_ear)
