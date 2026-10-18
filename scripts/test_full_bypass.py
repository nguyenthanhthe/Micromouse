import math
import re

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

# 1. TX:
route_tx = [
    (106.40, 71.74, 108.00, 73.34),
    (108.00, 73.34, 131.84, 73.34),
    (131.84, 73.34, 145.90, 87.40),
]

# 2. RX (bypasses Pad 6 on left):
route_rx = [
    (106.40, 69.20, 105.80, 69.20),
    (105.80, 69.20, 104.80, 70.20),
    (104.80, 70.20, 104.80, 75.80),
    (104.80, 75.80, 107.70, 75.80),
    (107.70, 75.80, 109.00, 74.50),
    (109.00, 74.50, 130.50, 74.50),
    (130.50, 74.50, 145.90, 89.90),
]

# 3. 5V (bypasses further left or goes below):
# J10.2 is at (106.40, 64.12)
# (106.40, 64.12) -> (105.00, 64.12) -> (103.80, 65.32) -> (103.80, 77.00) -> (107.70, 77.00) -> (109.00, 75.70)
# -> (143.50, 75.70) -> (150.40, 68.80) -> (151.60, 68.80) -> (153.30, 67.10) -> (156.70, 67.10)
route_5v = [
    (106.40, 64.12, 105.00, 64.12),
    (105.00, 64.12, 103.80, 65.32),
    (103.80, 65.32, 103.80, 77.00),
    (103.80, 77.00, 107.70, 77.00),
    (107.70, 77.00, 109.00, 75.70),
    (109.00, 75.70, 143.50, 75.70),
    (143.50, 75.70, 150.40, 68.80),
    (150.40, 68.80, 151.60, 68.80),
    (151.60, 68.80, 153.30, 67.10),
    (153.30, 67.10, 156.70, 67.10),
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
    pts1 = [(s1[0], s1[1]), (s1[2], s1[3]), ((s1[0]+s1[2])/2, (s1[1]+s1[3])/2)]
    pts2 = [(s2[0], s2[1]), (s2[2], s2[3]), ((s2[0]+s2[2])/2, (s2[1]+s2[3])/2)]
    d1 = min(dist_point_to_seg(p[0], p[1], s2[0], s2[1], s2[2], s2[3]) for p in pts1)
    d2 = min(dist_point_to_seg(p[0], p[1], s1[0], s1[1], s1[2], s1[3]) for p in pts2)
    return min(d1, d2)

# Check all internal clearances between 5V, RX, TX
all_routes = [('+5V0', s) for s in route_5v] + [('UART1_RX', s) for s in route_rx] + [('UART1_TX', s) for s in route_tx]

collisions = 0
for i in range(len(all_routes)):
    n1, s1 = all_routes[i]
    for j in range(i+1, len(all_routes)):
        n2, s2 = all_routes[j]
        if n1 != n2:
            d = seg_to_seg_dist(s1, s2)
            cl = d - 0.20
            if cl < 0.20:
                print(f"  CROSS COLLISION: {n1} vs {n2} clearance={cl:.3f}mm")
                print(f"    s1: {s1}")
                print(f"    s2: {s2}")
                collisions += 1

print(f"Internal Collisions: {collisions}")

# Check with other F.Cu segments
other_fcu = []
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    layer = m.group(6)
    net = m.group(7)
    w = float(m.group(5))
    if layer == 'F.Cu':
        if net in ['+5V0', 'UART1_TX', 'UART1_RX'] and min(y1,y2) < 91:
            continue
        other_fcu.append({'net': net, 'seg': (x1, y1, x2, y2), 'w': w})

for net, s in all_routes:
    for other in other_fcu:
        d = seg_to_seg_dist(s, other['seg'])
        cl = d - 0.10 - (other['w'] / 2.0)
        if cl < 0.20:
            print(f"  EXTERNAL COLLISION: {net} vs {other['net']} clearance={cl:.3f}mm")
            print(f"    new: {s}")
            print(f"    other: {other['seg']}")
            collisions += 1

print(f"Total Collisions: {collisions}")

# Check clearances to H1..H4
holes = {'H1': (121.54, 70.30), 'H2': (139.70, 70.25), 'H3': (139.68, 128.38), 'H4': (121.60, 128.21)}
print("\nClearances to Mounting Holes:")
for hname, (hx, hy) in holes.items():
    min_d = min(dist_point_to_seg(hx, hy, s[0], s[1], s[2], s[3]) for net, s in all_routes)
    to_drill = min_d - 0.10 - 1.10
    to_screw = min_d - 0.10 - 2.00
    print(f"  {hname}: min center dist = {min_d:.2f} mm | clearance to drill = {to_drill:.2f} mm | clearance to screw head = {to_screw:.2f} mm")
