import re

with open("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Map style assignment -> fill colour -> colour_rgb
# Find MANIFOLD_SOLID_BREP or CLOSED_SHELL or ADVANCED_BREP_SHAPE_REPRESENTATION
# Or simply parse all CARTESIAN_POINT and check geometry
# Even simpler: trace STYLED_ITEM to CARTESIAN_POINT

# Let's find all CARTESIAN_POINT in the file
pts = {}
for m in re.finditer(r"#(\d+)\s*=\s*CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text):
    pts[int(m.group(1))] = (float(m.group(2)), float(m.group(3)), float(m.group(4)))

print(f"Total points: {len(pts)}")

# Find color assignments
# #ID = COLOUR_RGB ( ... )
colors = {}
for m in re.finditer(r"#(\d+)\s*=\s*COLOUR_RGB\s*\(\s*'[^']*'\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)", text):
    cid = int(m.group(1))
    r, g, b = float(m.group(2)), float(m.group(3)), float(m.group(4))
    if r > 0.9 and g > 0.9 and b > 0.9:
        colors[cid] = "WHITE"
    elif r > 0.9 and g > 0.7 and b < 0.6:
        colors[cid] = "YELLOW"
    elif r < 0.1 and g < 0.1 and b < 0.1:
        colors[cid] = "BLACK"
    else:
        colors[cid] = "SILVER"

# STYLED_ITEM to find which items have which color
# Let's map FILL_AREA_STYLE_COLOUR, SURFACE_SIDE_STYLE, PRESENTATION_STYLE_ASSIGNMENT
# Or trace from #STYLED_ITEM
styled_items = re.findall(r"#\d+\s*=\s*STYLED_ITEM\s*\(\s*'[^']*'\s*,\s*\(\s*#(\d+)\s*\)\s*,\s*#(\d+)\s*\)", text)
# Let's find for each styled item what geometry it points to
print(f"Found {len(styled_items)} styled items")

# Let's inspect the bounding box of Bracket.step
with open("hardware/3dmodels/Bracket.step", "r", errors="ignore") as f:
    btext = f.read()
bpts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", btext)
b_xs = [float(p[0]) for p in bpts]
b_ys = [float(p[1]) for p in bpts]
b_zs = [float(p[2]) for p in bpts]
print("Bracket.step extents:")
print(f"  X: {min(b_xs):.2f} to {max(b_xs):.2f}")
print(f"  Y: {min(b_ys):.2f} to {max(b_ys):.2f}")
print(f"  Z: {min(b_zs):.2f} to {max(b_zs):.2f}")

with open("hardware/3dmodels/N20 Mini Micro Metall Gear Motor DC 3-6-12V v1.step", "r", errors="ignore") as f:
    ntext = f.read()
npts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", ntext)
n_xs = [float(p[0]) for p in npts]
n_ys = [float(p[1]) for p in npts]
n_zs = [float(p[2]) for p in npts]
print("N20 motor extents:")
print(f"  X: {min(n_xs):.2f} to {max(n_xs):.2f}")
print(f"  Y: {min(n_ys):.2f} to {max(n_ys):.2f}")
print(f"  Z: {min(n_zs):.2f} to {max(n_zs):.2f}")
