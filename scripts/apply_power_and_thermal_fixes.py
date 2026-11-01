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

seg_re = re.compile(
    r'(\t\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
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

# Parse all segments
all_segs = []
for m in seg_re.finditer(content):
    all_segs.append({
        'block': m.group(1),
        'x1': float(m.group(2)), 'y1': float(m.group(3)),
        'x2': float(m.group(4)), 'y2': float(m.group(5)),
        'w': float(m.group(6)), 'layer': m.group(7),
        'net': m.group(8)
    })

# Parse existing vias
existing_vias = []
for m in via_re.finditer(content):
    existing_vias.append({
        'x': float(m.group(1)), 'y': float(m.group(2)),
        'size': float(m.group(3)), 'net': m.group(7)
    })

# Parse pads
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
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    if not pos_m:
        continue
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        px = fx + float(pad_m.group(4))
        py = fy + float(pad_m.group(5))
        pnet = pad_m.group(6)
        pads.append({'x': px, 'y': py, 'net': pnet})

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

# --- 1. Widen Power Segments ---
target_widths = {
    '+BATT': 0.80,
    'Net-(J11-+)': 0.80,
    'MOT_L_P': 0.80,
    'MOT_L_N': 0.80,
    'MOT_R_P': 0.80,
    'MOT_R_N': 0.80,
    '+5V0': 0.60,
    '+3V3': 0.50,
}

# Determine safe width for each segment
widened_count = 0
replacements = {}
for i, s in enumerate(all_segs):
    if s['net'] not in target_widths:
        continue
    target_w = target_widths[s['net']]
    # Check minimum distance to other nets on same layer
    min_dist = 999.0
    for j, other in enumerate(all_segs):
        if i == j or other['layer'] != s['layer'] or other['net'] == s['net']:
            continue
        d = seg_to_seg_dist(s, other)
        if d < min_dist:
            min_dist = d
    
    # Also check pads of other nets
    for p in pads:
        if p['net'] != s['net'] and p['net'] != '':
            d = dist_point_to_seg(p['x'], p['y'], s['x1'], s['y1'], s['x2'], s['y2'])
            if d < min_dist:
                min_dist = d

    # Also check mounting holes H1..H4 (radius 1.1mm drill, 2.0mm screw head)
    holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]
    for hx, hy in holes:
        d = dist_point_to_seg(hx, hy, s['x1'], s['y1'], s['x2'], s['y2'])
        # keep at least 2.05mm away from hole center
        hole_allowed_w = 2 * max(0.1, (d - 2.05))
        if hole_allowed_w < target_w:
            target_w = min(target_w, hole_allowed_w)

    # Safe clearance rule: 0.20mm
    # min_dist - (w / 2) - (other_w / 2) >= 0.20 => w <= 2 * (min_dist - 0.20 - 0.10)
    max_safe_w = max(0.20, min(target_w, 2 * (min_dist - 0.30)))
    chosen_w = 0.20
    for cand in [0.80, 0.60, 0.50, 0.40, 0.30]:
        if cand <= max_safe_w and cand <= target_w:
            chosen_w = cand
            break

    if chosen_w > s['w']:
        # Replace block width
        old_block = s['block']
        new_block = re.sub(r'\(width\s+[-0-9\.]+\)', f'(width {chosen_w:.2f})', old_block)
        replacements[old_block] = new_block
        widened_count += 1
        s['w'] = chosen_w # update in-memory for via check

print(f"Widened {widened_count} power traces across +BATT, +5V, +3V3, and Motor outputs.")

new_content = content
for old_b, new_b in replacements.items():
    new_content = new_content.replace(old_b, new_b)

# --- 2. Add Safe Thermal and Stitching GND Vias ---
def is_safe_via(vx, vy, via_pad_size=0.60):
    via_r = via_pad_size / 2.0
    # Keep out of mounting holes >= 2.6mm
    holes = [(121.54, 70.30), (139.70, 70.25), (139.68, 128.38), (121.60, 128.21)]
    for hx, hy in holes:
        if math.hypot(vx - hx, vy - hy) < 2.6:
            return False
    # Existing vias >= 0.8mm
    for ev in existing_vias:
        if math.hypot(vx - ev['x'], vy - ev['y']) < 0.8:
            return False
    # Non-GND pads >= 1.3mm
    for p in pads:
        if p['net'] != 'GND':
            if math.hypot(vx - p['x'], vy - p['y']) < 1.3:
                return False
    # Non-GND segments >= 0.25mm copper clearance
    for s in all_segs:
        if s['net'] != 'GND':
            d = dist_point_to_seg(vx, vy, s['x1'], s['y1'], s['x2'], s['y2'])
            if d - via_r - (s['w'] / 2.0) < 0.25:
                return False
    return True

# Thermal via locations:
drv_candidates = [
    (113.5, 96.5), (116.5, 96.5),
    (115.0, 98.5),
    (116.5, 100.5), (116.5, 103.5),
    (119.5, 97.0), (122.5, 97.0),
]

power_candidates = [
    (107.5, 119.0), (110.5, 120.0),
    (108.5, 124.5), (110.5, 124.5),
    (106.0, 113.0), (108.0, 113.0),
]

buck_candidates = [
    (153.0, 125.5), (157.0, 128.5),
    (167.5, 125.5), (169.5, 128.5),
    (161.0, 131.0), (163.0, 131.0),
]

# Strategic stitching grid
grid_candidates = []
for gx in range(105, 188, 9):
    for gy in range(63, 138, 9):
        grid_candidates.append((float(gx), float(gy)))

all_candidates = drv_candidates + power_candidates + buck_candidates + grid_candidates
selected_vias = []
for vx, vy in all_candidates:
    if is_safe_via(vx, vy):
        if not any(math.hypot(vx - sv[0], vy - sv[1]) < 1.5 for sv in selected_vias):
            selected_vias.append((vx, vy))

print(f"Adding {len(selected_vias)} thermal GND stitching vias to the board.")

via_blocks = []
for vx, vy in selected_vias:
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
insert_pos = new_content.rfind(')')
new_content = new_content[:insert_pos] + "".join(via_blocks) + new_content[insert_pos:]

with pcb_file.open('w', encoding='utf-8') as f:
    f.write(new_content)

print(f"Successfully updated {pcb_file} with widened power traces and thermal GND vias!")
