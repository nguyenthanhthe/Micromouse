import re

# In Bracket.step, let's find the inner face that touches the motor
# An N20 motor has a flat top and bottom and curved sides, or curved top and flat sides
# Let's see the geometry of Bracket.stl:
with open("hardware/3dmodels/Bracket.stl", "rb") as f:
    f.read(80)
    import struct
    n = struct.unpack('<I', f.read(4))[0]
    verts = []
    for _ in range(n):
        d = f.read(50)
        v = struct.unpack('<3f3f3f3fH', d)
        for i in range(1, 4):
            verts.append((v[i*3]*1000, v[i*3+1]*1000, v[i*3+2]*1000))

# Inner cavity bounds (between the mounting ears):
# Mounting ears are at x < -6 and x > 6
cavity_verts = [p for p in verts if -6.0 <= p[0] <= 6.0]
print(f"Cavity points: {len(cavity_verts)}")
print(f"X cavity: {min(p[0] for p in cavity_verts):.2f} to {max(p[0] for p in cavity_verts):.2f} (width: {max(p[0] for p in cavity_verts) - min(p[0] for p in cavity_verts):.2f})")
print(f"Y cavity: {min(p[1] for p in cavity_verts):.2f} to {max(p[1] for p in cavity_verts):.2f} (length: {max(p[1] for p in cavity_verts) - min(p[1] for p in cavity_verts):.2f})")
print(f"Z cavity: {min(p[2] for p in cavity_verts):.2f} to {max(p[2] for p in cavity_verts):.2f} (height: {max(p[2] for p in cavity_verts) - min(p[2] for p in cavity_verts):.2f})")
