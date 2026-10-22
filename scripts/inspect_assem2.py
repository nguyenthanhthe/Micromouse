import re

with open("hardware/3dmodels/Assem2.STEP", "r", errors="ignore") as f:
    text = f.read()

# Let's find NAUO (NEXT_ASSEMBLY_USAGE_OCCURRENCE) or MAPPED_ITEM in Assem2.STEP
nauo = re.findall(r"NEXT_ASSEMBLY_USAGE_OCCURRENCE\s*\(\s*'([^']*)'[\s\S]*?\)", text)
print("NAUO in Assem2.STEP:", nauo)

# Let's find AXIS2_PLACEMENT_3D associated with components or check the placement of Bracket vs N20
mapped = re.findall(r"MAPPED_ITEM\s*\(\s*'([^']*)'[\s\S]*?\)", text)
print("Mapped items:", len(mapped))

# Let's find all CARTESIAN_POINT in Assem2.STEP
pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
xs = [float(p[0]) for p in pts]
ys = [float(p[1]) for p in pts]
zs = [float(p[2]) for p in pts]
print(f"Assem2 extents: X=[{min(xs):.2f}, {max(xs):.2f}], Y=[{min(ys):.2f}, {max(ys):.2f}], Z=[{min(zs):.2f}, {max(zs):.2f}]")
