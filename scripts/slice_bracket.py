import struct

with open("hardware/3dmodels/Bracket.stl", "rb") as f:
    f.read(80)
    n = struct.unpack('<I', f.read(4))[0]
    triangles = []
    for _ in range(n):
        d = f.read(50)
        v = struct.unpack('<3f3f3f3fH', d)
        triangles.append(v)

# Note that coordinates in Bracket.stl were in meters: e.g. 0.011 = 11mm
# Let's inspect the bounding box and the shape in mm
scale = 1000.0 # to mm
all_v = []
for t in triangles:
    for i in range(1, 4):
        all_v.append((t[i*3]*scale, t[i*3+1]*scale, t[i*3+2]*scale))

# Let's check cross-section at X = 0 (middle of the bracket)
mid_x_pts = [p for p in all_v if abs(p[0]) < 1.0]
print(f"Points near X=0: {len(mid_x_pts)}")
print("Y extents at X=0:", min(p[1] for p in mid_x_pts), "to", max(p[1] for p in mid_x_pts))
print("Z extents at X=0:", min(p[2] for p in mid_x_pts), "to", max(p[2] for p in mid_x_pts))

# Let's see the inner cavity shape along Y and Z:
# In an N20 motor:
# The brass gearbox is 10mm high, 12mm wide, 9mm long (rectangular)
# The silver DC motor body is 12mm diameter (or 10mm flat-to-flat, 12mm curved)
# Let's check what cavity Bracket.stl has:
print("\nUnique Z levels:", sorted(list(set(round(p[2], 1) for p in all_v))))
print("Unique Y levels:", sorted(list(set(round(p[1], 1) for p in all_v))))
print("Unique X levels:", sorted(list(set(round(p[0], 1) for p in all_v))))
