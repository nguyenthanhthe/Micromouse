import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# In KiCad, footprints start with (footprint "..." (layer "...") (uuid "...") (at X Y [ROT])
def get_footprints():
    # split by (footprint
    chunks = text.split('(footprint ')
    fps = {}
    for c in chunks[1:]:
        header = c[:300]
        ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', header)
        if ref_m and at_m:
            ref = ref_m.group(1)
            x = float(at_m.group(1))
            y = float(at_m.group(2))
            rot = float(at_m.group(3) or 0)
            fps[ref] = (x, y, rot, c)
    return fps

fps = get_footprints()
for h in ['H1', 'H2', 'H3', 'H4']:
    if h in fps:
        x, y, rot, _ = fps[h]
        print(f"{h}: at ({x:.2f}, {y:.2f})")

if 'H1' in fps and 'H2' in fps:
    x1, y1 = fps['H1'][0], fps['H1'][1]
    x2, y2 = fps['H2'][0], fps['H2'][1]
    cx = (x1 + x2)/2
    cy = (y1 + y2)/2
    print(f"Right motor center: ({cx:.2f}, {cy:.2f})")

if 'U1' in fps:
    ux, uy, urot, uc = fps['U1']
    print(f"U1 at ({ux:.2f}, {uy:.2f}), rot={urot}")
    # find pads in U1
    pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)', uc)
    import math
    rad = math.radians(urot)
    for p_num, px, py in pads:
        px, py = float(px), float(py)
        gx = ux + px * math.cos(rad) - py * math.sin(rad)
        gy = uy + px * math.sin(rad) + py * math.cos(rad)
        # Check distance to right motor center
        dist_x = gx - cx
        dist_y = gy - cy
        if abs(dist_x) < 20 and abs(dist_y) < 30:
            print(f"  U1 Pin {p_num:4s}: global ({gx:.2f}, {gy:.2f}) | dx={dist_x:6.2f}, dy={dist_y:6.2f}")
