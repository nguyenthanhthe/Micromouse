import math

# J10 Pad 6 is at (106.40, 74.28), pad diameter = 1.70mm
# We want RX to come down to Y = 75.80 at X = 104.80, run horizontally past Pad 6 to X = 108.00,
# then angle up at 45 to Y = 74.50 at X = 109.30!

rx_segs = [
    (106.40, 69.20, 105.80, 69.20),
    (105.80, 69.20, 104.80, 70.20),
    (104.80, 70.20, 104.80, 75.80),
    (104.80, 75.80, 107.70, 75.80),
    (107.70, 75.80, 109.00, 74.50),
    (109.00, 74.50, 130.50, 74.50),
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

# Check clearance from Pad 6 at (106.40, 74.28)
p6_x, p6_y = 106.40, 74.28
pad_r = 0.85
trace_r = 0.10
for s in rx_segs:
    d = dist_point_to_seg(p6_x, p6_y, s[0], s[1], s[2], s[3])
    cl = d - pad_r - trace_r
    print(f"Clearance to Pad 6 for {s}: {cl:.3f} mm")

# Check clearance from H1 (121.54, 70.30)
h1_x, h1_y = 121.54, 70.30
min_h1_tx = min(dist_point_to_seg(h1_x, h1_y, s[0], s[1], s[2], s[3]) for s in tx_segs)
min_h1_rx = min(dist_point_to_seg(h1_x, h1_y, s[0], s[1], s[2], s[3]) for s in rx_segs)
print(f"H1 vs TX: min dist = {min_h1_tx:.2f}mm, screw clearance = {min_h1_tx - 0.1 - 2.0:.2f}mm")
print(f"H1 vs RX: min dist = {min_h1_rx:.2f}mm, screw clearance = {min_h1_rx - 0.1 - 2.0:.2f}mm")
