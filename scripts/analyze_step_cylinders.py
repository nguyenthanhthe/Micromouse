import re

def analyze_cylinders(filename):
    with open(filename, 'r', errors='ignore') as f:
        text = f.read()
    
    # CYLINDRICAL_SURFACE
    # Find cylinder radii
    cylinders = re.findall(r"CYLINDRICAL_SURFACE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", text)
    print(f"--- {filename} ---")
    print(f"Cylindrical surfaces found: {len(cylinders)}")
    radii = set()
    for c in cylinders:
        radii.add(float(c[1]))
    print("Radii:", sorted(list(radii)))

analyze_cylinders("hardware/3dmodels/Bracket.step")
analyze_cylinders("hardware/3dmodels/N20_Spacer_6mm.step")
