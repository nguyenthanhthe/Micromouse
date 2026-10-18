import math

# Test the 68.10mm route for +5V0
# Edge cuts horizontal line is at Y = 67.337 mm
# Edge clearance rule is 0.600 mm.
# Required Y >= 67.337 + 0.600 + trace_w/2 = 67.337 + 0.600 + 0.100 = 68.037 mm!
# If Y = 68.10 mm:
# Clearance to Edge.Cuts = 68.10 - 0.10 - 67.337 = 0.663 mm! (> 0.600 mm rule!)
# Clearance to H1 (121.54, 70.30):
# dist_center = 70.30 - 68.10 = 2.20 mm!
# Clearance to 2.2mm drill hole (r=1.10): 2.20 - 1.10 - 0.10 = 1.00 mm!
# Clearance to 4.0mm screw head (r=2.00): 2.20 - 2.00 - 0.10 = +0.10 mm!
# Clearance to H2 (139.70, 70.25):
# dist_center = 70.25 - 68.10 = 2.15 mm!
# Clearance to 2.2mm drill hole (r=1.10): 2.15 - 1.10 - 0.10 = 0.95 mm!
# Clearance to 4.0mm screw head (r=2.00): 2.15 - 2.00 - 0.10 = +0.05 mm!

print("Testing geometry for +5V0 at Y = 68.15 mm:")
y_5v = 68.15
cl_edge = y_5v - 0.10 - 67.337
print(f"  Clearance to Edge.Cuts: {cl_edge:.3f} mm (Rule >= 0.600 mm: {'PASS' if cl_edge >= 0.600 else 'FAIL'})")

h1_dist = 70.30 - y_5v
h1_drill = h1_dist - 1.10 - 0.10
h1_screw = h1_dist - 2.00 - 0.10
print(f"  H1: center={h1_dist:.3f}mm, drill_cl={h1_drill:.3f}mm, screw_cl={h1_screw:.3f}mm")

h2_dist = 70.25 - y_5v
h2_drill = h2_dist - 1.10 - 0.10
h2_screw = h2_dist - 2.00 - 0.10
print(f"  H2: center={h2_dist:.3f}mm, drill_cl={h2_drill:.3f}mm, screw_cl={h2_screw:.3f}mm")

# Test TX at Y = 72.60 mm:
y_tx = 72.60
tx_h1_dist = y_tx - 70.30
tx_drill = tx_h1_dist - 1.10 - 0.10
tx_screw = tx_h1_dist - 2.00 - 0.10
print(f"\nTX at Y={y_tx} mm vs H1: center={tx_h1_dist:.3f}mm, drill_cl={tx_drill:.3f}mm, screw_cl={tx_screw:.3f}mm")

# Test RX at Y = 73.80 mm:
y_rx = 73.80
rx_h1_dist = y_rx - 70.30
rx_drill = rx_h1_dist - 1.10 - 0.10
rx_screw = rx_h1_dist - 2.00 - 0.10
print(f"RX at Y={y_rx} mm vs H1: center={rx_h1_dist:.3f}mm, drill_cl={rx_drill:.3f}mm, screw_cl={rx_screw:.3f}mm")

print(f"Spacing TX to RX: {y_rx - y_tx - 0.20:.3f} mm (Rule >= 0.200 mm)")
print(f"Spacing 5V to TX: {y_tx - y_5v - 0.20:.3f} mm (Rule >= 0.200 mm)")
