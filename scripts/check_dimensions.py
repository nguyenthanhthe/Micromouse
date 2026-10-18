import trimesh

# Check wheel
wheel = trimesh.load('hardware/3dmodels/Roda 34 mm.STEP')
wb = wheel.bounds
print("=== Wheel (Roda 34 mm) ===")
print(f"Bounds: X=[{wb[0][0]:.2f}, {wb[1][0]:.2f}], Y=[{wb[0][1]:.2f}, {wb[1][1]:.2f}], Z=[{wb[0][2]:.2f}, {wb[1][2]:.2f}]")
dx = wb[1][0] - wb[0][0]
dy = wb[1][1] - wb[0][1]
dz = wb[1][2] - wb[0][2]
print(f"Dimensions: {dx:.2f} x {dy:.2f} x {dz:.2f} mm")
print(f"Wheel diameter: ~{max(dx, dy, dz):.2f} mm")

# Check ITR1502
try:
    itr = trimesh.load('hardware/3dmodels/ITR1502SR40A.step')
    ib = itr.bounds
    print("\n=== ITR1502SR40A ===")
    print(f"Bounds: X=[{ib[0][0]:.2f}, {ib[1][0]:.2f}], Y=[{ib[0][1]:.2f}, {ib[1][1]:.2f}], Z=[{ib[0][2]:.2f}, {ib[1][2]:.2f}]")
    print(f"Dimensions: {ib[1][0]-ib[0][0]:.2f} x {ib[1][1]-ib[0][1]:.2f} x {ib[1][2]-ib[0][2]:.2f} mm")
except Exception as e:
    print(f"ITR load error: {e}")
