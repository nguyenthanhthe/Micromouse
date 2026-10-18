from build123d import import_step

# Check wheel
w = import_step('hardware/3dmodels/Roda 34 mm.STEP')
bb = w.bounding_box()
print("=== Wheel Roda 34 mm ===")
print(f"X: [{bb.min.X:.2f}, {bb.max.X:.2f}] (size {bb.size.X:.2f})")
print(f"Y: [{bb.min.Y:.2f}, {bb.max.Y:.2f}] (size {bb.size.Y:.2f})")
print(f"Z: [{bb.min.Z:.2f}, {bb.max.Z:.2f}] (size {bb.size.Z:.2f})")

# Check ITR1502
try:
    itr = import_step('hardware/3dmodels/ITR1502SR40A.step')
    ibb = itr.bounding_box()
    print("\n=== ITR1502SR40A ===")
    print(f"X: [{ibb.min.X:.2f}, {ibb.max.X:.2f}] (size {ibb.size.X:.2f})")
    print(f"Y: [{ibb.min.Y:.2f}, {ibb.max.Y:.2f}] (size {ibb.size.Y:.2f})")
    print(f"Z: [{ibb.min.Z:.2f}, {ibb.max.Z:.2f}] (size {ibb.size.Z:.2f})")
except Exception as e:
    print(f"ITR error: {e}")
