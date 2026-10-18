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

# Proposed replacement segments:
new_5v = [
    (106.40, 64.10, 108.30, 66.00),
    (108.30, 66.00, 155.60, 66.00),
    (155.60, 66.00, 156.70, 67.10),
]

new_tx = [
    (145.90, 87.40, 133.00, 74.50),
    (133.00, 74.50, 109.16, 74.50),
    (109.16, 74.50, 106.40, 71.74),
]

new_rx = [
    (145.90, 89.90, 129.50, 73.50),
    (129.50, 73.50, 107.50, 73.50),
    (107.50, 73.50, 105.70, 71.70),
    (105.70, 71.70, 105.70, 69.90),
    (105.70, 69.90, 106.40, 69.20),
]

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
    # Sample points on segments
    pts1 = [(s1[0], s1[1]), (s1[2], s1[3]), ((s1[0]+s1[2])/2, (s1[1]+s1[3])/2)]
    pts2 = [(s2[0], s2[1]), (s2[2], s2[3]), ((s2[0]+s2[2])/2, (s2[1]+s2[3])/2)]
    d1 = min(dist_point_to_seg(p[0], p[1], s2[0], s2[1], s2[2], s2[3]) for p in pts1)
    d2 = min(dist_point_to_seg(p[0], p[1], s1[0], s1[1], s1[2], s1[3]) for p in pts2)
    return min(d1, d2)

# Check all existing segments on F.Cu except the ones we are replacing
existing_fcu = []
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    layer = m.group(6)
    net = m.group(7)
    w = float(m.group(5))
    if layer == 'F.Cu':
        # Skip existing segments of these nets that we are replacing
        if net == '+5V0' and y1 < 70 and y2 < 70 and x1 < 157 and x2 < 157:
            continue
        if net == 'UART1_TX' and y1 < 88 and y2 < 88:
            continue
        if net == 'UART1_RX' and y1 < 90 and y2 < 90:
            continue
        existing_fcu.append({'net': net, 'seg': (x1, y1, x2, y2), 'w': w})

print(f"Total other F.Cu segments to check against: {len(existing_fcu)}")

# Check clearances of new segments
print("\n--- Checking clearances of proposed new segments ---")
for s_new, net in [(s, '+5V0') for s in new_5v] + [(s, 'UART1_TX') for s in new_tx] + [(s, 'UART1_RX') for s in new_rx]:
    for other in existing_fcu:
        d = seg_to_seg_dist(s_new, other['seg'])
        clearance = d - 0.10 - (other['w'] / 2.0)
        if clearance < 0.20:
            print(f"  COLLISION/TIGHT: net {net} vs {other['net']} clearance={clearance:.3f}mm")
            print(f"    new: {s_new}")
            print(f"    other: {other['seg']}")

# Check clearance between proposed segments themselves
all_new = [('5V', s) for s in new_5v] + [('TX', s) for s in new_tx] + [('RX', s) for s in new_rx]
for i in range(len(all_new)):
    n1, s1 = all_new[i]
    for j in range(i+1, len(all_new)):
        n2, s2 = all_new[j]
        if n1 != n2:
            d = seg_to_seg_dist(s1, s2)
            clearance = d - 0.20 # both width 0.2mm
            if clearance < 0.20:
                print(f"  INTERNAL CLEARANCE VIOLATION: {n1} vs {n2} clearance={clearance:.3f}mm: {s1} vs {s2}")

# Check clearance to mounting holes H1-H4
holes = {
    'H1': (121.54, 70.30),
    'H2': (139.70, 70.25),
    'H3': (139.68, 128.38),
    'H4': (121.60, 128.21)
}
print("\n--- Clearances to Mounting Holes H1-H4 for all new segments ---")
for ref, (hx, hy) in holes.items():
    for net, s in all_new:
        d = dist_point_to_seg(hx, hy, s[0], s[1], s[2], s[3])
        edge_to_drill = d - 0.10 - 1.10
        edge_to_screw = d - 0.10 - 2.00
        if d < 3.5:
            print(f"  Hole {ref} vs {net}: center_dist={d:.2f}mm, to_drill={edge_to_drill:.2f}mm, to_screw={edge_to_screw:.2f}mm")
