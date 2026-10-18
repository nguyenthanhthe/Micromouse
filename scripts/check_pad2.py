import math
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check distance of (108.3, 129.4) to (107.99, 129.745)
dx = 108.3 - 107.99
dy = 129.4 - 129.745
dist = math.sqrt(dx*dx + dy*dy)
print(f"Dist from (108.3, 129.4) to Pad 2 (107.99, 129.745): {dist:.4f} mm")

# Pad 2 size is 0.8 x 0.95 (in Y: height 0.8, width 0.95 or rotated 270: width 0.95, height 0.8)
# If Pad 2 center is (107.99, 129.745), bounding box is:
# X: [107.99 - 0.475, 107.99 + 0.475] = [107.515, 108.465]
# Y: [129.745 - 0.4, 129.745 + 0.4] = [129.345, 130.145]
# (108.3, 129.4) is INSIDE Pad 2!
print("Is (108.3, 129.4) inside Pad 2?", 107.515 <= 108.3 <= 108.465 and 129.345 <= 129.4 <= 130.145)
