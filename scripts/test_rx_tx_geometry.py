import math

# If RX uses the outer bypass on X=105.3:
# RX pad is at (106.40, 69.20)
# (106.40, 69.20) -> (106.40, 70.10) -> (105.30, 71.20) -> (105.30, 73.80) -> (106.00, 74.50) -> (130.40, 74.50) -> (145.90, 89.90)

# TX pad is at (106.40, 71.74)
# (106.40, 71.74) -> (108.00, 73.34) -> (131.84, 73.34) -> (145.90, 87.40)

rx_segs = [
    (106.40, 69.20, 106.40, 70.10),
    (106.40, 70.10, 105.30, 71.20),
    (105.30, 71.20, 105.30, 73.80),
    (105.30, 73.80, 106.00, 74.50),
    (106.00, 74.50, 130.50, 74.50),
    (130.50, 74.50, 145.90, 89.90),
]

tx_segs = [
    (106.40, 71.74, 108.00, 73.34),
    (108.00, 73.34, 131.84, 73.34),
    (131.84, 73.34, 145.90, 87.40),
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

min_clearance = 999
for s1 in rx_segs:
    for s2 in tx_segs:
        d = seg_to_seg_dist(s1, s2)
        cl = d - 0.20
        if cl < min_clearance:
            min_clearance = cl

print(f"Min clearance between RX and TX: {min_clearance:.3f} mm")

# Check clearance from H1 (121.54, 70.30)
h1_x, h1_y = 121.54, 70.30
for name, segs in [('TX', tx_segs), ('RX', rx_segs)]:
    for s in segs:
        d = dist_point_to_seg(h1_x, h1_y, s[0], s[1], s[2], s[3])
        print(f"H1 vs {name} segment {s}: dist={d:.2f}mm, edge_to_drill={d-0.1-1.1:.2f}mm, edge_to_screw={d-0.1-2.0:.2f}mm")
