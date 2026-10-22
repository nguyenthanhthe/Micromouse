import re

with open("hardware/3dmodels/N20_Spacer_6mm.step", "r", errors="ignore") as f:
    text = f.read()

pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
xs = [float(p[0]) for p in pts]
ys = [float(p[1]) for p in pts]
zs = [float(p[2]) for p in pts]
print(f"Spacer extents: X=[{min(xs):.2f}, {max(xs):.2f}], Y=[{min(ys):.2f}, {max(ys):.2f}], Z=[{min(zs):.2f}, {max(zs):.2f}]")

# Let's inspect planes and cylinders in N20_Spacer_6mm
cyls = re.findall(r"CYLINDRICAL_SURFACE\s*\(\s*'[^']*'\s*,\s*#\d+\s*,\s*([-\d\.eE]+)\s*\)", text)
print("Spacer cylinder radii:", sorted(list(set(float(c) for c in cyls))))
