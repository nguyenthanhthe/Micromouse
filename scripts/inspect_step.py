import re

def inspect_step_points(filename):
    with open(filename, 'r', errors='ignore') as f:
        text = f.read()
    
    # CARTESIAN_POINT ( '', ( x, y, z ) )
    pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^\']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
    if pts:
        xs = [float(p[0]) for p in pts]
        ys = [float(p[1]) for p in pts]
        zs = [float(p[2]) for p in pts]
        print(f"{filename}:")
        print(f"  X: {min(xs):.3f} to {max(xs):.3f} (size: {max(xs)-min(xs):.3f})")
        print(f"  Y: {min(ys):.3f} to {max(ys):.3f} (size: {max(ys)-min(ys):.3f})")
        print(f"  Z: {min(zs):.3f} to {max(zs):.3f} (size: {max(zs)-min(zs):.3f})")
        
inspect_step_points("hardware/3dmodels/Bracket.step")
inspect_step_points("hardware/3dmodels/N20_Spacer_6mm.step")
inspect_step_points("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step")
