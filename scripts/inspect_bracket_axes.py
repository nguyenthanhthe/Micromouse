import re

with open("hardware/3dmodels/Bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Let's inspect ADVANCED_FACE and surfaces in Bracket.step
faces = re.findall(r"ADVANCED_FACE\s*\(\s*'([^']*)'[\s\S]*?\)", text)
print(f"Total faces in Bracket.step: {len(faces)}")

# Let's find cylindrical surfaces:
# In trace_step_holes.py we saw:
# Cylinder r=5.00 (dia=10.00) at pt=[7.5, -1.5, 0.0]
# Cylinder r=5.00 (dia=10.00) at pt=[-7.5, -1.5, 0.0]
# Cylinder r=2.00, r=1.00
# What axis do the r=5.0 cylinders have?
cyl_matches = re.finditer(r"#(\d+)\s*=\s*CYLINDRICAL_SURFACE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", text)
for cm in cyl_matches:
    eid = cm.group(1)
    pl_id = cm.group(2)
    radius = float(cm.group(3))
    # find axis2_placement_3d
    pl_m = re.search(r"#" + pl_id + r"\s*=\s*AXIS2_PLACEMENT_3D\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*#(\d+)\s*,\s*#(\d+)\s*\)", text)
    if pl_m:
        pt_id, ax_id, ref_id = pl_m.group(1), pl_m.group(2), pl_m.group(3)
        # get pt and ax
        pt_m = re.search(r"#" + pt_id + r"\s*=\s*CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
        ax_m = re.search(r"#" + ax_id + r"\s*=\s*DIRECTION\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
        if pt_m and ax_m:
            print(f"Cyl #{eid}: r={radius:.2f}, pt=({float(pt_m.group(1)):.2f}, {float(pt_m.group(2)):.2f}, {float(pt_m.group(3)):.2f}), dir=({float(ax_m.group(1)):.2f}, {float(ax_m.group(2)):.2f}, {float(ax_m.group(3)):.2f})")
