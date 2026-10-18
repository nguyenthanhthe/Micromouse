import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Load geometry from earlier
# Parse pads, segments, vias...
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
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', fp)
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    if not pos_m or not ref_m:
        continue
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    rot = float(pos_m.group(3)) if pos_m.group(3) else 0.0
    ref = ref_m.group(1)

    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)\s+\(size\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layers\s+([^\)]+)\)[\s\S]*?(?:\(net\s+"([^"]*)"\))?', fp):
        pnum = pad_m.group(1)
        ptype = pad_m.group(2)
        pshape = pad_m.group(3)
        lx = float(pad_m.group(4))
        ly = float(pad_m.group(5))
        sw = float(pad_m.group(7))
        sh = float(pad_m.group(8))
        layers = pad_m.group(9)
        pnet = pad_m.group(10) if pad_m.group(10) else ""

        rad = math.radians(rot)
        gx = fx + lx * math.cos(rad) - ly * math.sin(rad)
        gy = fy + lx * math.sin(rad) + ly * math.cos(rad)

        pads.append({
            'ref': ref, 'num': pnum, 'x': gx, 'y': gy,
            'w': sw, 'h': sh, 'radius': max(sw, sh) / 2.0,
            'type': ptype, 'layers': layers, 'net': pnet
        })

seg_re = re.compile(
    r'(\t\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)

segments = []
for m in seg_re.finditer(content):
    segments.append({
        'block': m.group(1),
        'x1': float(m.group(2)), 'y1': float(m.group(3)),
        'x2': float(m.group(4)), 'y2': float(m.group(5)),
        'w': float(m.group(6)), 'layer': m.group(7),
        'net': m.group(8)
    })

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

all_vias = []
for m in via_re.finditer(content):
    all_vias.append({
        'x': float(m.group(1)), 'y': float(m.group(2)),
        'size': float(m.group(3)), 'drill': float(m.group(4)),
        'net': m.group(7)
    })
orig_vias = all_vias[:141]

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

def is_inside_board(x, y, margin=1.5):
    if x < 101.14 + margin or x > 191.13 - margin:
        return False
    if 111.0 <= x <= 150.0:
        if y < 67.34 + margin or y > 131.24 - margin:
            return False
    else:
        if y < 58.44 + margin or y > 139.94 - margin:
            return False
    if x > 183.0 and y < 66.5:
        if (x - y) > (183.13 - 58.44 - margin):
            return False
    if x > 183.0 and y > 131.9:
        if (x + y) > (183.13 + 139.94 - margin):
            return False
    return True

holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]

def is_safe_thermal_via(vx, vy, via_pad_size=0.60):
    via_r = via_pad_size / 2.0
    # 1. Must be comfortably inside physical PCB
    if not is_inside_board(vx, vy, margin=1.5):
        return False
    # 2. Must keep out of all 4 mounting holes >= 2.8mm
    for hx, hy in holes:
        if math.hypot(vx - hx, vy - hy) < 2.8:
            return False
    # 3. Must be >= 1.2mm away from existing vias
    for ev in orig_vias:
        if math.hypot(vx - ev['x'], vy - ev['y']) < 1.2:
            return False
    # 4. Must be >= 0.20mm clearance to non-GND pads
    for p in pads:
        if p['net'] != 'GND':
            d = math.hypot(vx - p['x'], vy - p['y'])
            if d - via_r - p['radius'] < 0.20:
                return False
    # 5. Must be >= 0.20mm clearance to all non-GND segments on both layers
    for s in segments:
        if s['net'] != 'GND':
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            if d - via_r - (s['w'] / 2.0) < 0.20:
                return False
    return True

# Thermal via candidates targeting heat dissipation zones:
# 1. Motor Driver DRV8833 thermal zone
drv_vias = [
    (113.5, 96.5), (116.5, 96.5),
    (115.0, 98.5),
    (113.5, 100.5), (116.5, 100.5),
    (114.5, 103.5), (116.5, 103.5),
    (119.5, 97.0), (122.5, 97.0),
    (118.5, 100.5), (118.5, 103.5),
]

# 2. Power PMOS Q1, Battery J11, Bulk Caps C3/C5
power_vias = [
    (107.5, 119.0), (110.5, 120.0),
    (108.5, 124.5), (110.5, 124.5),
    (106.0, 113.0), (108.0, 113.0),
    (106.0, 122.5), (107.5, 126.0),
]

# 3. Buck 5V 3A Module thermal dissipation
buck_vias = [
    (153.0, 125.5), (157.0, 128.5),
    (167.5, 125.5), (169.5, 128.5),
    (161.0, 131.0), (163.0, 131.0),
    (155.0, 136.0), (167.0, 136.0),
]

# 4. STM32 MCU thermal dissipation
mcu_vias = [
    (168.0, 124.0), (168.0, 126.0), (168.0, 128.0),
    (163.0, 126.0), (163.0, 128.0),
]

# 5. Open ground pour stitching points across the board
grid_vias = []
for gx in [106.0, 115.0, 125.0, 135.0, 145.0, 155.0, 165.0, 175.0, 185.0]:
    for gy in [63.0, 72.0, 81.0, 90.0, 99.0, 108.0, 117.0, 126.0, 135.0]:
        grid_vias.append((gx, gy))

candidate_list = drv_vias + power_vias + buck_vias + mcu_vias + grid_vias
approved_thermal_vias = []
for vx, vy in candidate_list:
    if is_safe_thermal_via(vx, vy):
        # check distance to previously approved vias
        if not any(math.hypot(vx - av[0], vy - av[1]) < 1.5 for av in approved_thermal_vias):
            approved_thermal_vias.append((vx, vy))

print(f"Total Approved Thermal GND Vias: {len(approved_thermal_vias)}")
print("Categories:")
print(f"  Under DRV8833 Motor Driver: {[v for v in approved_thermal_vias if 112 <= v[0] <= 123 and 93 <= v[1] <= 104]}")
print(f"  Around Power PMOS Q1 & Battery J11: {[v for v in approved_thermal_vias if 105 <= v[0] <= 112 and 112 <= v[1] <= 127]}")
print(f"  Around Buck 5V 3A Module: {[v for v in approved_thermal_vias if 152 <= v[0] <= 170 and 125 <= v[1] <= 138]}")
