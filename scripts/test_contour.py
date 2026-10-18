import matplotlib.pyplot as plt
from shapely.geometry import Point, box, Polygon
from shapely.ops import unary_union
import numpy as np

# Coordinates
hole_x = 9.0
ear_r = 4.25
w_motor = 12.0 # exactly 12mm motor width
y_front = 4.25
y_back = -21.0 # 21mm behind hole center, supports full motor body

# 1. Ear circles
c_left = Point(-hole_x, 0).buffer(ear_r, resolution=64)
c_right = Point(hole_x, 0).buffer(ear_r, resolution=64)

# 2. Ear bridge between -w_motor/2 and hole_x
bridge = box(-hole_x, -ear_r, hole_x, ear_r)

# 3. Central bed with rounded rear corners
# Rectangle from X = -w_motor/2 to +w_motor/2, Y from y_back to y_front
# Let's round the rear corners using buffer or filleted polygon
raw_bed = box(-w_motor/2, y_back, w_motor/2, y_front)

# Union ears and bed
profile = unary_union([c_left, c_right, bridge, raw_bed])

# Let's apply a small buffer trick to fillet inside corners and round rear corners:
# or construct smooth polygon directly
poly = profile.buffer(1.5, resolution=32).buffer(-1.5, resolution=32)

print("Area:", poly.area)
print("Bounds:", poly.bounds)

fig, ax = plt.subplots(figsize=(8, 6))
x, y = poly.exterior.xy
ax.plot(x, y, color='#0077b6', linewidth=2, label='Contoured Spacer Outline')
ax.fill(x, y, color='#90e0ef', alpha=0.5)

# Plot holes
ax.plot([-hole_x, hole_x], [0, 0], 'ro', label='M2 Holes (pitch 18mm)')
circle_h1 = plt.Circle((-hole_x, 0), 1.25, color='white', ec='red')
circle_h2 = plt.Circle((hole_x, 0), 1.25, color='white', ec='red')
ax.add_patch(circle_h1)
ax.add_patch(circle_h2)

# Plot motor outline
motor_rect = plt.Rectangle((-6, y_back), 12, abs(y_back) + y_front, fill=False, edgecolor='gray', linestyle='--', label='N20 Motor Body')
ax.add_patch(motor_rect)

ax.set_aspect('equal')
ax.grid(True, linestyle=':', alpha=0.6)
ax.set_title("Optimized Contoured Spacer Profile (Bo cong như gá N20)")
ax.set_xlabel("X (mm)")
ax.set_ylabel("Y (mm)")
ax.legend()

plt.tight_layout()
plt.savefig('C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/contour_test.png')
print("Saved contour_test.png")
