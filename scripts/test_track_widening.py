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

# Extract all segments
all_segs = []
for m in seg_re.finditer(content):
    all_segs.append({
        'x1': float(m.group(1)), 'y1': float(m.group(2)),
        'x2': float(m.group(3)), 'y2': float(m.group(4)),
        'w': float(m.group(5)), 'layer': m.group(6),
        'net': m.group(7)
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

# For each segment of power nets, find max possible width that keeps clearance >= 0.20mm to other nets on same layer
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

proposed_widths = []
for i, s in enumerate(all_segs):
    if s['net'] not in target_widths:
        continue
    target_w = target_widths[s['net']]
    # Find minimum distance to other nets on same layer
    min_dist = 999.0
    for j, other in enumerate(all_segs):
        if i == j or other['layer'] != s['layer'] or other['net'] == s['net']:
            continue
        d = seg_to_seg_dist(s, other)
        # distance between centerlines
        if d < min_dist:
            min_dist = d

    # Required: min_dist - (w / 2) - (other_w / 2) >= 0.20mm (DRC clearance)
    # So max_w = 2 * (min_dist - 0.20 - other_w/2)
    # Assume other_w ~ 0.20
    max_safe_w = max(0.20, min(target_w, 2 * (min_dist - 0.20 - 0.10)))
    # Round to standard widths: 0.8, 0.6, 0.5, 0.4, 0.3, 0.2
    chosen_w = 0.20
    for cand in [0.80, 0.60, 0.50, 0.40, 0.30]:
        if cand <= max_safe_w and cand <= target_w:
            chosen_w = cand
            break
    proposed_widths.append({'net': s['net'], 'orig_w': s['w'], 'new_w': chosen_w, 'max_safe': max_safe_w, 'min_dist': min_dist})

print(f"Total power segments analyzed: {len(proposed_widths)}")
summary = {}
for p in proposed_widths:
    summary.setdefault((p['net'], p['new_w']), 0)
    summary[(p['net'], p['new_w'])] += 1

print("\nProposed Width Distribution by Net:")
for (net, w), count in sorted(summary.items()):
    print(f"  {net:15s} width={w:.2f}mm: {count:2d} segments")
