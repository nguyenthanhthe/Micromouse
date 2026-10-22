import re

with open("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Let's find CYLINDRICAL_SURFACE in this file
cyls = re.findall(r"CYLINDRICAL_SURFACE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", text)
print(f"Cylinders: {len(cyls)}")
radii = set(float(c[1]) for c in cyls)
print("Radii:", sorted(list(radii)))

# find planes
planes = re.findall(r"PLANE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*\)", text)
print(f"Planes: {len(planes)}")

# Let's find all CARTESIAN_POINT
pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
xs = [float(p[0]) for p in pts]
ys = [float(p[1]) for p in pts]
zs = [float(p[2]) for p in pts]
print(f"Total points: {len(pts)}")
print(f"X: {min(xs):.2f} to {max(xs):.2f}")
print(f"Y: {min(ys):.2f} to {max(ys):.2f}")
print(f"Z: {min(zs):.2f} to {max(zs):.2f}")
