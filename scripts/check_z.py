import re

def get_z_extents_of_cylinder(filename, target_x, target_y, r_target):
    with open(filename, 'r', errors='ignore') as f:
        content = f.read()
    
    # We want to know where the faces / circles or edges are along the cylinder axis
    # Let's inspect planes and circles in the file
    planes = re.findall(r"PLANE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*\)", content)
    circles = re.findall(r"CIRCLE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", content)
    print(f"File {filename}: {len(planes)} planes, {len(circles)} circles")

    # Let's find all CARTESIAN_POINT z values
    pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", content)
    z_vals = [float(p[2]) for p in pts]
    z_unique = sorted(list(set(round(z, 3) for z in z_vals)))
    print("Unique Z coords:", z_unique)

get_z_extents_of_cylinder("hardware/3dmodels/Bracket.step", 9.0, -1.5, 1.0)
get_z_extents_of_cylinder("hardware/3dmodels/N20_Spacer_6mm.step", 9.0, 0.0, 1.25)
