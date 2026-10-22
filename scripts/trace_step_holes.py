import re

def parse_step(filename):
    with open(filename, 'r', errors='ignore') as f:
        content = f.read()
    
    # Clean whitespace and handle multi-line
    statements = re.findall(r"#(\d+)\s*=\s*([^;]+);", content, re.DOTALL)
    entities = {}
    for sid, sval in statements:
        sval_clean = " ".join(sval.split())
        m = re.match(r"([A-Z_0-9]+)\s*\((.*)\)", sval_clean)
        if m:
            entities[int(sid)] = (m.group(1), m.group(2))
        else:
            entities[int(sid)] = ("COMPLEX", sval_clean)
            
    points = {}
    for eid, (etype, eargs) in entities.items():
        if etype == 'CARTESIAN_POINT':
            # e.g. 'NONE', ( 1.0, 2.0, 3.0 )
            cm = re.search(r"\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)", eargs)
            if cm:
                points[eid] = [float(cm.group(1)), float(cm.group(2)), float(cm.group(3))]
                
    print(f"=== {filename} ===")
    for eid, (etype, eargs) in entities.items():
        if etype == 'CYLINDRICAL_SURFACE':
            parts = [p.strip() for p in eargs.split(',')]
            # usually name, placement_ref, radius
            pl_ref = re.search(r"#(\d+)", parts[1])
            radius = float(parts[2]) if len(parts) > 2 else 0.0
            if pl_ref:
                pid = int(pl_ref.group(1))
                if pid in entities:
                    _, pl_args = entities[pid]
                    pt_ref = re.search(r"#(\d+)", pl_args)
                    if pt_ref:
                        pt = points.get(int(pt_ref.group(1)))
                        print(f"  Cylinder r={radius:.2f} (dia={radius*2:.2f}) at pt={pt}")

parse_step("hardware/3dmodels/Bracket.step")
parse_step("hardware/3dmodels/N20_Spacer_6mm.step")
