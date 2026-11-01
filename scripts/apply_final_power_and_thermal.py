import re
import math
import uuid
from pathlib import Path

pcb_file = Path('hardware/Mircomouse.kicad_pcb').resolve()
_REPO = Path(__file__).resolve().parents[1]
if not pcb_file.is_relative_to(_REPO):
    raise SystemExit(f'pcb path escapes the repository: {pcb_file}')
with open(pcb_file, 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Remove any vias beyond index 141 (strip out the naive 69 vias)
via_re = re.compile(
    r'(\t\(via\s+'
    r'\(at\s+[-0-9\.]+\s+[-0-9\.]+\)\s+'
    r'\(size\s+[-0-9\.]+\)\s+'
    r'\(drill\s+[-0-9\.]+\)\s+'
    r'\(layers\s+"[^"]+"\s+"[^"]+"\)\s+'
    r'(?:\(free\)\s+)?'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)

vias_found = list(via_re.finditer(content))
print(f"Total vias found in file: {len(vias_found)}")
if len(vias_found) > 141:
    to_remove_vias = vias_found[141:]
    print(f"Removing {len(to_remove_vias)} old test vias...")
    for m in to_remove_vias:
        content = content.replace(m.group(1), '')

# 2. Reset all segment widths to 0.20mm baseline before applying strict widening
seg_block_re = re.compile(
    r'(\t\(segment\s+'
    r'\(start\s+[-0-9\.]+\s+[-0-9\.]+\)\s+'
    r'\(end\s+[-0-9\.]+\s+[-0-9\.]+\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"[^"]+"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)

def reset_width(match):
    full_block = match.group(1)
    return re.sub(r'\(width\s+[-0-9\.]+\)', '(width 0.2)', full_block)

content = seg_block_re.sub(reset_width, content)
print("Reset all segments to clean 0.20mm baseline.")

# 3. Parse elements from the clean content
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

segments = []
for m in seg_block_re.finditer(content):
    segments.append({
        'block': m.group(1),
        'x1': float(re.search(r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)', m.group(1)).group(1)),
        'y1': float(re.search(r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)', m.group(1)).group(2)),
        'x2': float(re.search(r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)', m.group(1)).group(1)),
        'y2': float(re.search(r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)', m.group(1)).group(2)),
        'w': 0.20,
        'layer': re.search(r'\(layer\s+"([^"]+)"\)', m.group(1)).group(1),
        'net': re.search(r'\(net\s+"([^"]*)"\)', m.group(1)).group(1)
    })

orig_vias = []
for m in via_re.finditer(content):
    at_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)\)', m.group(1))
    sz_m = re.search(r'\(size\s+([-0-9\.]+)\)', m.group(1))
    dr_m = re.search(r'\(drill\s+([-0-9\.]+)\)', m.group(1))
    net_m = re.search(r'\(net\s+"([^"]*)"\)', m.group(1))
    orig_vias.append({
        'x': float(at_m.group(1)), 'y': float(at_m.group(2)),
        'size': float(sz_m.group(1)), 'drill': float(dr_m.group(1)),
        'net': net_m.group(1)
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

def seg_to_seg_dist(s1, s2):
    pts1 = [(s1['x1'], s1['y1']), (s1['x2'], s1['y2']), ((s1['x1']+s1['x2'])/2, (s1['y1']+s1['y2'])/2)]
    pts2 = [(s2['x1'], s2['y1']), (s2['x2'], s2['y2']), ((s2['x1']+s2['x2'])/2, (s2['y1']+s2['y2'])/2)]
    d1 = min(dist_point_to_seg(p[0], p[1], s2['x1'], s2['y1'], s2['x2'], s2['y2']) for p in pts1)
    d2 = min(dist_point_to_seg(p[0], p[1], s1['x1'], s1['y1'], s1['x2'], s1['y2']) for p in pts2)
    return min(d1, d2)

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

holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]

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

def can_use_width(s, test_w, seg_idx):
    half_w = test_w / 2.0
    for p in pads:
        if p['net'] != s['net'] and p['net'] != '':
            pad_layers = p['layers']
            if s['layer'] in pad_layers or ('F.Cu' in pad_layers and 'B.Cu' in pad_layers):
                d = dist_point_to_seg(p['x'], p['y'], s['x1'], s['y1'], s['x2'], s['y2'])
                if d - half_w - p['radius'] < 0.160:
                    return False

    for j, other in enumerate(segments):
        if j == seg_idx or other['layer'] != s['layer'] or other['net'] == s['net']:
            continue
        d = seg_to_seg_dist(s, other)
        if d - half_w - (other['w'] / 2.0) < 0.160:
            return False

    for v in orig_vias:
        if v['net'] != s['net']:
            d = dist_point_to_seg(v['x'], v['y'], s['x1'], s['y1'], s['x2'], s['y2'])
            if d - half_w - (v['size'] / 2.0) < 0.160:
                return False

    for hx, hy in holes:
        d = dist_point_to_seg(hx, hy, s['x1'], s['y1'], s['x2'], s['y2'])
        if d - half_w - 1.10 < 0.30:
            return False

    pts = [(s['x1'], s['y1']), (s['x2'], s['y2']), ((s['x1']+s['x2'])/2, (s['y1']+s['y2'])/2)]
    for px, py in pts:
        if not is_inside_board(px, py, margin=0.60 + half_w):
            return False

    return True

replacements = {}
widened_count = 0
for i, s in enumerate(segments):
    if s['net'] in power_targets:
        best_w = 0.20
        for cand_w in power_targets[s['net']]:
            if can_use_width(s, cand_w, i):
                best_w = cand_w
                break
        if best_w > 0.20:
            old_block = s['block']
            new_block = re.sub(r'\(width\s+[-0-9\.]+\)', f'(width {best_w:.2f})', old_block)
            replacements[old_block] = new_block
            s['w'] = best_w
            widened_count += 1

print(f"Applying strict widening to {widened_count} power segments...")
for old_b, new_b in replacements.items():
    content = content.replace(old_b, new_b)

# --- 4. Thermal Vias ---
def is_safe_thermal_via(vx, vy, via_pad_size=0.60):
    via_r = via_pad_size / 2.0
    if not is_inside_board(vx, vy, margin=1.5):
        return False
    for hx, hy in holes:
        if math.hypot(vx - hx, vy - hy) < 2.8:
            return False
    for ev in orig_vias:
        if math.hypot(vx - ev['x'], vy - ev['y']) < 1.2:
            return False
    for p in pads:
        if p['net'] != 'GND':
            d = math.hypot(vx - p['x'], vy - p['y'])
            if d - via_r - p['radius'] < 0.20:
                return False
    for s in segments:
        if s['net'] != 'GND':
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            if d - via_r - (s['w'] / 2.0) < 0.20:
                return False
    return True

candidate_list = [
    # DRV8833
    (113.5, 96.5), (116.5, 96.5), (115.0, 98.5), (116.5, 100.5), (116.5, 103.5), (122.5, 97.0), (118.5, 100.5),
    # Q1 & Battery J11
    (107.5, 119.0), (110.5, 120.0), (108.5, 124.5), (110.5, 124.5), (106.0, 113.0), (108.0, 113.0), (107.5, 126.0), (106.0, 126.0),
    # Buck 5V 3A
    (157.0, 128.5), (167.5, 125.5), (161.0, 131.0), (163.0, 131.0), (167.0, 136.0), (163.0, 126.0), (163.0, 128.0), (165.0, 126.0), (165.0, 135.0),
]

# Add safe grid stitching points
for gx in [106.0, 115.0, 125.0, 135.0, 145.0, 155.0, 165.0, 175.0, 185.0]:
    for gy in [63.0, 72.0, 81.0, 90.0, 99.0, 108.0, 117.0, 126.0, 135.0]:
        candidate_list.append((gx, gy))

approved_vias = []
for vx, vy in candidate_list:
    if is_safe_thermal_via(vx, vy):
        if not any(math.hypot(vx - av[0], vy - av[1]) < 1.5 for av in approved_vias):
            approved_vias.append((vx, vy))

print(f"Adding {len(approved_vias)} approved thermal GND stitching vias.")

via_blocks = []
for vx, vy in approved_vias:
    u = str(uuid.uuid4())
    v_str = (
        f"\t(via\n"
        f"\t\t(at {vx:.6f} {vy:.6f})\n"
        f"\t\t(size 0.6)\n"
        f"\t\t(drill 0.3)\n"
        f"\t\t(layers \"F.Cu\" \"B.Cu\")\n"
        f"\t\t(net \"GND\")\n"
        f"\t\t(uuid \"{u}\")\n"
        f"\t)\n"
    )
    via_blocks.append(v_str)

# Insert via blocks before closing paren
insert_pos = content.rfind(')')
content = content[:insert_pos] + "".join(via_blocks) + content[insert_pos:]

with pcb_file.open('w', encoding='utf-8') as f:
    f.write(content)

print(f"Successfully updated {pcb_file} with strictly validated power trace widths and thermal vias!")
