import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

seg_re = re.compile(
    r'\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

via_re = re.compile(
    r'\(via\s+'
    r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(size\s+([-0-9\.]+)\)\s+'
    r'\(drill\s+([-0-9\.]+)\)\s+'
    r'\(layers\s+"([^"]+)"\s+"([^"]+)"\)\s+'
    r'(?:\(free\)\s+)?'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

# Extract pads
footprints = []
idx = 0
while True:
    pos = content.find('(footprint ', idx)
    if pos == -1:
        break
    depth = 0
    end_pos = pos
    for j in range(pos, len(content)):
        if content[j] == '(':
            depth += 1
        elif content[j] == ')':
            depth -= 1
            if depth == 0:
                end_pos = j + 1
                break
    footprints.append(content[pos:end_pos])
    idx = end_pos

pads = []
for fp in footprints:
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    if not ref_m or not pos_m:
        continue
    ref = ref_m.group(1)
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        pnum = pad_m.group(1)
        px = fx + float(pad_m.group(4))
        py = fy + float(pad_m.group(5))
        pnet = pad_m.group(6)
        ptype = pad_m.group(2)
        pads.append({'ref': ref, 'num': pnum, 'x': px, 'y': py, 'net': pnet, 'type': ptype})

# Extract segments and vias
segments = []
for m in seg_re.finditer(content):
    segments.append({
        'x1': float(m.group(1)), 'y1': float(m.group(2)),
        'x2': float(m.group(3)), 'y2': float(m.group(4)),
        'w': float(m.group(5)), 'layer': m.group(6),
        'net': m.group(7)
    })

existing_vias = []
for m in via_re.finditer(content):
    existing_vias.append({
        'x': float(m.group(1)), 'y': float(m.group(2)),
        'size': float(m.group(3)), 'net': m.group(7)
    })

def dist_point_to_seg(px, py, x1, y1, x2, y2):
    dx = x2 - x1
    dy = y2 - y1
    if dx == 0 and dy == 0:
        return math.hypot(px - x1, py - y1)
    t = ((px - x1) * dx + (py - y1) * dy) / (dx * dx + dy * dy)
    t = max(0.0, min(1.0, t))
    cx = x1 + t * dx
    cy = y1 + t * dy
    return math.hypot(px - cx, py - cy)

# Mounting holes
holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]

def is_safe_via_location(vx, vy, via_pad_size=0.60):
    via_r = via_pad_size / 2.0
    # Check mounting holes (keep out >= 2.6mm)
    for hx, hy in holes:
        if math.hypot(vx - hx, vy - hy) < 2.6:
            return False
    # Check existing vias (>= 0.6mm center-to-center)
    for ev in existing_vias:
        if math.hypot(vx - ev['x'], vy - ev['y']) < 0.8:
            return False
    # Check pads (if not GND pad, keep clearance >= 0.35mm)
    for p in pads:
        if p['net'] != 'GND':
            d = math.hypot(vx - p['x'], vy - p['y'])
            if d < 1.3: # pad radius ~ 0.85 + via_r 0.3 + 0.15 cl
                return False
    # Check segments of non-GND nets
    for s in segments:
        if s['net'] != 'GND':
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            # clearance = d - via_r - (s['w'] / 2)
            if d - via_r - (s['w'] / 2.0) < 0.25:
                return False
    return True

# Candidate thermal locations:
# 1. Under/around DRV8833 (X in [112, 118], Y in [93, 104])
drv_candidates = [
    (114.5, 93.5), (116.5, 93.5),
    (113.5, 96.5), (116.5, 96.5),
    (115.0, 98.5),
    (113.5, 100.5), (116.5, 100.5),
    (114.5, 103.5), (116.5, 103.5),
    (119.5, 97.0), # right next to Pin 6 GND
    (122.5, 97.0),
]

# 2. Around Q1 & Battery J11 & bulk caps C3/C5 (X in [106, 115], Y in [115, 126])
power_candidates = [
    (107.5, 119.0), (109.0, 122.0), (110.5, 120.0),
    (106.0, 122.5), (108.5, 124.5), (110.5, 124.5),
    (106.0, 113.0), (108.0, 113.0),
]

# 3. Around Buck 5V 3A module (X in [152, 170], Y in [126, 136])
buck_candidates = [
    (153.0, 125.5), (155.0, 127.0), (157.0, 128.5),
    (167.5, 125.5), (169.5, 128.5), (171.5, 127.0),
    (161.0, 131.0), (163.0, 131.0), (160.0, 133.0), (164.0, 133.0),
]

# 4. Board ground stitching grid
grid_candidates = []
for gx in range(104, 188, 7):
    for gy in range(62, 138, 7):
        grid_candidates.append((float(gx), float(gy)))

all_candidates = drv_candidates + power_candidates + buck_candidates + grid_candidates

valid_vias = []
for vx, vy in all_candidates:
    if is_safe_via_location(vx, vy):
        # ensure no duplicate
        if not any(math.hypot(vx - v[0], vy - v[1]) < 1.0 for v in valid_vias):
            valid_vias.append((vx, vy))

print(f"Total safe thermal/stitching GND vias found: {len(valid_vias)}")
print("Sample valid vias:")
for v in valid_vias[:15]:
    print(f"  GND via at ({v[0]:.2f}, {v[1]:.2f})")
