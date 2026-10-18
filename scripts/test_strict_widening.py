import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Parse footprints & pads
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

# Parse segments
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

# Parse original 141 vias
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

def seg_to_seg_dist(s1, s2):
    pts1 = [(s1['x1'], s1['y1']), (s1['x2'], s1['y2']), ((s1['x1']+s1['x2'])/2, (s1['y1']+s1['y2'])/2)]
    pts2 = [(s2['x1'], s2['y1']), (s2['x2'], s2['y2']), ((s2['x1']+s2['x2'])/2, (s2['y1']+s2['y2'])/2)]
    d1 = min(dist_point_to_seg(p[0], p[1], s2['x1'], s2['y1'], s2['x2'], s2['y2']) for p in pts1)
    d2 = min(dist_point_to_seg(p[0], p[1], s1['x1'], s1['y1'], s1['x2'], s1['y2']) for p in pts2)
    return min(d1, d2)

# Board boundary test
def is_inside_board(x, y, margin=1.2):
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

# Power net targets
power_targets = {
    '+BATT': [0.80, 0.60, 0.50, 0.40, 0.30],
    'Net-(J11-+)': [0.80, 0.60, 0.50, 0.40, 0.30],
    'MOT_L_P': [0.80, 0.60, 0.50, 0.40, 0.30],
    'MOT_L_N': [0.80, 0.60, 0.50, 0.40, 0.30],
    'MOT_R_P': [0.80, 0.60, 0.50, 0.40, 0.30],
    'MOT_R_N': [0.80, 0.60, 0.50, 0.40, 0.30],
    '+5V0': [0.60, 0.50, 0.40, 0.30],
    '+3V3': [0.50, 0.40, 0.30],
}

holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]

# Function to check if a segment width passes strict DRC
def can_use_width(s, test_w, seg_idx):
    half_w = test_w / 2.0
    # Check clearance to all pads of different nets on same layer
    for p in pads:
        if p['net'] != s['net'] and p['net'] != '':
            # check if pad is on same layer
            pad_layers = p['layers']
            if s['layer'] in pad_layers or 'F.Cu' in pad_layers and 'B.Cu' in pad_layers: # thru_hole
                d = dist_point_to_seg(p['x'], p['y'], s['x1'], s['y1'], s['x2'], s['y2'])
                cl = d - half_w - p['radius']
                if cl < 0.160: # strict 6.3 mil clearance
                    return False

    # Check clearance to all other segments of different nets on same layer
    for j, other in enumerate(segments):
        if j == seg_idx or other['layer'] != s['layer'] or other['net'] == s['net']:
            continue
        d = seg_to_seg_dist(s, other)
        cl = d - half_w - (other['w'] / 2.0)
        if cl < 0.160:
            return False

    # Check clearance to original vias of different nets
    for v in orig_vias:
        if v['net'] != s['net']:
            d = dist_point_to_seg(v['x'], v['y'], s['x1'], s['y1'], s['x2'], s['y2'])
            cl = d - half_w - (v['size'] / 2.0)
            if cl < 0.160:
                return False

    # Check mounting holes
    for hx, hy in holes:
        d = dist_point_to_seg(hx, hy, s['x1'], s['y1'], s['x2'], s['y2'])
        if d - half_w - 1.10 < 0.30: # at least 0.3mm from 2.2mm drill
            return False

    # Check board edge clearance (0.60mm rule)
    pts = [(s['x1'], s['y1']), (s['x2'], s['y2']), ((s['x1']+s['x2'])/2, (s['y1']+s['y2'])/2)]
    for px, py in pts:
        if not is_inside_board(px, py, margin=0.60 + half_w):
            return False

    return True

# Compute optimized widths
optimized_widths = {}
widened_count = 0
for i, s in enumerate(segments):
    if s['net'] in power_targets:
        best_w = 0.20
        for cand_w in power_targets[s['net']]:
            if can_use_width(s, cand_w, i):
                best_w = cand_w
                break
        if best_w > 0.20:
            optimized_widths[i] = best_w
            s['w'] = best_w # update in-memory
            widened_count += 1

print(f"Verified {widened_count} power segments that can be safely widened!")
summary = {}
for idx, w in optimized_widths.items():
    net = segments[idx]['net']
    summary.setdefault((net, w), 0)
    summary[(net, w)] += 1

for (net, w), c in sorted(summary.items()):
    print(f"  {net:15s} widened to {w:.2f}mm: {c:2d} segments")
