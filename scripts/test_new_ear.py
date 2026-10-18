from build123d import *
import matplotlib.pyplot as plt
from shapely.geometry import Point, box, Polygon
from shapely.ops import unary_union

# Let's test the new ear shape with clearance cut:
hole_x = 9.0
hole_d = 2.5
w_motor = 11.6    # slim 11.6mm bed (completely hidden under 12mm motor)
h_base = 6.0
y_front = 3.2     # pulled back from 4.25 to 3.2mm
y_back = -20.5    # 20.5mm behind hole center

# Ear shape: centered at (+/- hole_x, 0)
# Instead of a huge circle of radius 4.25, let's use an ear with:
# - inner transition to body: smooth
# - outer radius: 3.2mm around hole (wall thickness 1.95mm for M2)
# - corner chamfer: 45 degree chamfer of 1.5mm on the outer corners

# Let's construct with Shapely first to verify profile
c_left = Point(-hole_x, 0).buffer(3.2, resolution=64)
c_right = Point(hole_x, 0).buffer(3.2, resolution=64)
bridge = box(-hole_x, -3.2, hole_x, 3.2)
bed = box(-w_motor/2, y_back, w_motor/2, y_front)

poly = unary_union([c_left, c_right, bridge, bed])
# Smooth fillets
poly = poly.buffer(1.2, resolution=32).buffer(-1.2, resolution=32)

print("Bounds:", poly.bounds)
print(f"Max X: {poly.bounds[2]:.2f} mm (reduced from 13.25mm)")
print(f"Max Y: {poly.bounds[3]:.2f} mm (reduced from 4.25mm)")
