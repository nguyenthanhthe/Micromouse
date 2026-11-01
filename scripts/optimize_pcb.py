import re
import math
import uuid
from pathlib import Path

pcb_file = 'hardware/Mircomouse.kicad_pcb'
with open(pcb_file, 'r', encoding='utf-8') as f:
    content = f.read()

print("1. Removing any dogleg GND segments crossing XSHUT_2 on B.Cu...")
bad_gnd_segs = [
    r'\t\(segment\s+\(start\s+181\.15\s+98\.35\)[\s\S]*?\t\)\n',
    r'\t\(segment\s+\(start\s+181\.25\s+93\.55\)[\s\S]*?\t\)\n',
    r'\t\(segment\s+\(start\s+177\.775\s+94\.975\)[\s\S]*?\t\)\n',
    r'\t\(segment\s+\(start\s+177\.775\s+94\.5\)[\s\S]*?\t\)\n',
    r'\t\(segment\s+\(start\s+178\.725\s+93\.55\)[\s\S]*?\t\)\n',
]
for pat in bad_gnd_segs:
    content = re.sub(pat, '', content)

print("2. Removing old test vias beyond 141 baseline...")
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
print(f"Total vias found: {len(vias_found)}")
if len(vias_found) > 141:
    to_remove = vias_found[141:]
    print(f"Removing {len(to_remove)} test vias beyond 141...")
    for m in to_remove:
        content = content.replace(m.group(1), '')

print("3. Resetting all segments to clean 0.20mm baseline...")
seg_block_re = re.compile(
    r'(\t\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+[-0-9\.]+\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)
def reset_to_base(m):
    block = m.group(1)
    return re.sub(r'\(width\s+[-0-9\.]+\)', '(width 0.2)', block)
content = seg_block_re.sub(reset_to_base, content)

print("4. Tuning Zone 1 (F.Cu) and Zone 0 (B.Cu) thermal relief parameters...")
def fix_zones(text):
    z_idx = text.find('(layers "F.Cu")')
    if z_idx != -1:
        z_start = text.rfind('(zone', 0, z_idx)
        z_end = text.find('\n  )', z_idx)
        if z_end != -1:
            z_end += 4
            z_block = text[z_start:z_end]
            z_block_fixed = re.sub(r'\(min_thickness\s+[-0-9\.]+\)', '(min_thickness 0.1)', z_block)
            z_block_fixed = re.sub(r'\(thermal_gap\s+[-0-9\.]+\)', '(thermal_gap 0.2)', z_block_fixed)
            z_block_fixed = re.sub(r'\(thermal_bridge_width\s+[-0-9\.]+\)', '(thermal_bridge_width 0.2)', z_block_fixed)
            text = text[:z_start] + z_block_fixed + text[z_end:]
    return text
content = fix_zones(content)

print("5. Parsing footprints and pads with exact KiCad coordinate transform...")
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

    pad_idx = 0
    while True:
        p_start = fp.find('(pad ', pad_idx)
        if p_start == -1:
            break
        p_depth = 0
        p_end = p_start
        for k in range(p_start, len(fp)):
            if fp[k] == '(':
                p_depth += 1
            elif fp[k] == ')':
                p_depth -= 1
                if p_depth == 0:
                    p_end = k + 1
                    break
        pad_block = fp[p_start:p_end]
        pad_idx = p_end

        header_m = re.match(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)', pad_block)
        at_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', pad_block)
        sz_m = re.search(r'\(size\s+([-0-9\.]+)\s+([-0-9\.]+)\)', pad_block)
        lay_m = re.search(r'\(layers\s+([^\)]+)\)', pad_block)
        net_m = re.search(r'\(net\s+"([^"]*)"\)', pad_block)

        if not (header_m and at_m and sz_m and lay_m):
            continue

        pnum = header_m.group(1)
        ptype = header_m.group(2)
        pshape = header_m.group(3)
        lx = float(at_m.group(1))
        ly = float(at_m.group(2))
        prot = float(at_m.group(3)) if at_m.group(3) else 0.0
        sw = float(sz_m.group(1))
        sh = float(sz_m.group(2))
        layers = lay_m.group(1)
        pnet = net_m.group(1) if net_m else ""

        # KiCad angle in Cartesian coordinates is -rot
        rad = math.radians(-rot)
        gx = fx + lx * math.cos(rad) - ly * math.sin(rad)
        gy = fy + lx * math.sin(rad) + ly * math.cos(rad)
        total_rot = -(rot + prot)

        pads.append({
            'ref': ref, 'num': pnum, 'type': ptype, 'shape': pshape,
            'x': gx, 'y': gy, 'w': sw, 'h': sh, 'rot': total_rot,
            'layers': layers, 'net': pnet,
            'extent': max(sw, sh) / 2.0
        })

print(f"Parsed {len(pads)} pads successfully.")

# 6. Parse baseline segments and original vias
segments = []
for m in seg_block_re.finditer(content):
    segments.append({
        'block': m.group(1),
        'x1': float(m.group(2)), 'y1': float(m.group(3)),
        'x2': float(m.group(4)), 'y2': float(m.group(5)),
        'w': 0.20,
        'layer': m.group(6),
        'net': m.group(7)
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

holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]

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

def dist_point_to_pad(px, py, pad):
    dx = px - pad['x']
    dy = py - pad['y']
    rad = math.radians(-pad['rot'])
    lx = dx * math.cos(rad) - dy * math.sin(rad)
    ly = dx * math.sin(rad) + dy * math.cos(rad)

    hw = pad['w'] / 2.0
    hh = pad['h'] / 2.0
    if pad['shape'] == 'circle':
        return math.hypot(lx, ly) - hw
    else:
        cx = max(-hw, min(hw, lx))
        cy = max(-hh, min(hh, ly))
        return math.hypot(lx - cx, ly - cy)

def dist_seg_to_pad(s, pad):
    seg_len = math.hypot(s['x2'] - s['x1'], s['y2'] - s['y1'])
    steps = max(2, int(math.ceil(seg_len / 0.10)))
    min_d = 1e9
    for i in range(steps + 1):
        t = i / float(steps)
        sx = s['x1'] + t * (s['x2'] - s['x1'])
        sy = s['y1'] + t * (s['y2'] - s['y1'])
        # Distance to pad boundary, considering bounding extent
        d_box = dist_point_to_pad(sx, sy, pad)
        # Conservative check against pad extent circle to catch any orientation nuances
        d_circle = math.hypot(sx - pad['x'], sy - pad['y']) - pad['extent']
        d = min(d_box, d_circle + 0.05) # Safe hybrid
        if d < min_d:
            min_d = d
    return min_d

def dist_seg_to_seg(s1, s2):
    pts1 = [
        (s1['x1'], s1['y1']), (s1['x2'], s1['y2']),
        ((s1['x1']+s1['x2'])/2, (s1['y1']+s1['y2'])/2)
    ]
    pts2 = [
        (s2['x1'], s2['y1']), (s2['x2'], s2['y2']),
        ((s2['x1']+s2['x2'])/2, (s2['y1']+s2['y2'])/2)
    ]
    d1 = min(dist_point_to_seg(p[0], p[1], s2['x1'], s2['y1'], s2['x2'], s2['y2']) for p in pts1)
    d2 = min(dist_point_to_seg(p[0], p[1], s1['x1'], s1['y1'], s1['x2'], s1['y2']) for p in pts2)
    return min(d1, d2)

# 7. Safe Thermal Vias Selection
def is_safe_thermal_via(vx, vy, via_pad_size=0.60):
    via_r = via_pad_size / 2.0
    if not is_inside_board(vx, vy, margin=1.5):
        return False
    for hx, hy in holes:
        if math.hypot(vx - hx, vy - hy) < 2.5:
            return False
    for ev in orig_vias:
        if math.hypot(vx - ev['x'], vy - ev['y']) < 1.2:
            return False
    for p in pads:
        if p['net'] != 'GND':
            d = dist_point_to_pad(vx, vy, p)
            if d - via_r < 0.35:
                return False
        else:
            d = math.hypot(vx - p['x'], vy - p['y'])
            if d < 0.6:
                return False
    for s in segments:
        if s['net'] != 'GND':
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            if d - via_r - (s['w'] / 2.0) < 0.30:
                return False
    return True

candidate_list = [
    # DRV8833 motor driver
    (113.5, 96.5), (116.5, 96.5), (115.0, 98.5), (116.5, 100.5), (116.5, 103.5), (122.5, 97.0), (118.5, 100.5),
    # Q1 PMOS & Battery J11
    (107.5, 119.0), (110.5, 120.0), (108.5, 124.5), (110.5, 124.5), (106.0, 113.0), (108.0, 113.0), (107.5, 126.0), (106.0, 126.0),
    # Buck 5V 3A module
    (157.0, 128.5), (167.5, 125.5), (161.0, 131.0), (163.0, 131.0), (167.0, 136.0), (163.0, 126.0), (163.0, 128.0), (165.0, 126.0), (165.0, 135.0),
]
for gx in [106.0, 115.0, 125.0, 135.0, 145.0, 155.0, 165.0, 175.0, 185.0]:
    for gy in [63.0, 72.0, 81.0, 90.0, 99.0, 108.0, 117.0, 126.0, 135.0]:
        if abs(gx - 185.0) < 1.0 and abs(gy - 135.0) < 1.0:
            continue
        candidate_list.append((gx, gy))

approved_vias = []
for vx, vy in candidate_list:
    if is_safe_thermal_via(vx, vy):
        if not any(math.hypot(vx - av[0], vy - av[1]) < 1.5 for av in approved_vias):
            approved_vias.append((vx, vy))

print(f"Selected {len(approved_vias)} verified safe thermal GND vias.")

# 8. IPC-2221 Trunk + Neck-down Track Widening
power_targets = {
    '+BATT': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    'Net-(J11-+)': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    'MOT_L_P': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    'MOT_L_N': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    'MOT_R_P': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    'MOT_R_N': [0.80, 0.60, 0.50, 0.40, 0.30, 0.25],
    '+5V0': [0.60, 0.50, 0.40, 0.30, 0.25],
    '+3V3': [0.50, 0.40, 0.30, 0.25],
}

def can_widen_segment(s, test_w, seg_idx):
    half_w = test_w / 2.0
    REQ_CLEARANCE = 0.200 # Conservative 0.200mm clearance margin

    # 1. Pads
    for p in pads:
        is_layer_match = ('*.Cu' in p['layers']) or (s['layer'] in p['layers'])
        if not is_layer_match:
            continue
        if p['net'] != s['net']:
            d = dist_seg_to_pad(s, p)
            if d - half_w < REQ_CLEARANCE:
                return False
        else:
            # Neck down if segment connects to pad
            end1_d = dist_point_to_pad(s['x1'], s['y1'], p)
            end2_d = dist_point_to_pad(s['x2'], s['y2'], p)
            if min(end1_d, end2_d) < 0.2:
                if test_w > min(p['w'], p['h']) * 0.90:
                    return False

    # 2. Segments of other nets
    for j, other in enumerate(segments):
        if j == seg_idx or other['layer'] != s['layer'] or other['net'] == s['net']:
            continue
        d = dist_seg_to_seg(s, other)
        if d - half_w - (other['w'] / 2.0) < REQ_CLEARANCE:
            return False

    # 3. Existing vias of other nets
    for v in orig_vias:
        if v['net'] != s['net']:
            d = dist_point_to_seg(v['x'], v['y'], s['x1'], s['y1'], s['x2'], s['y2'])
            if d - half_w - (v['size'] / 2.0) < REQ_CLEARANCE:
                return False

    # 4. Thermal vias of GND
    if s['net'] != 'GND':
        for vx, vy in approved_vias:
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            if d - half_w - 0.30 < REQ_CLEARANCE:
                return False

    # 5. Mounting holes
    for hx, hy in holes:
        d = dist_point_to_seg(hx, hy, s['x1'], s['y1'], s['x2'], s['y2'])
        if d - half_w - 1.10 < 0.30:
            return False

    # 6. Board boundary
    pts = [
        (s['x1'], s['y1']), (s['x2'], s['y2']),
        ((s['x1']+s['x2'])/2, (s['y1']+s['y2'])/2)
    ]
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
            if can_widen_segment(s, cand_w, i):
                best_w = cand_w
                break
        if best_w > 0.20:
            old_block = s['block']
            new_block = re.sub(r'\(width\s+[-0-9\.]+\)', f'(width {best_w:.2f})', old_block)
            replacements[old_block] = new_block
            s['w'] = best_w
            widened_count += 1

print(f"Widened {widened_count} power segments to robust trunk widths with IPC neck-downs.")
for old_b, new_b in replacements.items():
    content = content.replace(old_b, new_b)

# 9. Insert Thermal Vias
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

insert_pos = content.rfind(')')
content = content[:insert_pos] + "".join(via_blocks) + content[insert_pos:]

with Path(pcb_file).open('w', encoding='utf-8') as f:
    f.write(content)

print(f"Successfully wrote optimized layout to {pcb_file}!")
