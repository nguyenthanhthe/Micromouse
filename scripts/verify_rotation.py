import re, math

# Compare with DRC reports:
# DRC reported:
# Pad 2 of C3: (104.4800, 117.6400)
# C3 is at (104.48, 120.76, 90). Pad 2 is at (3.12, 0, 90).
fx, fy, rot = 104.48, 120.76, 90.0
lx, ly = 3.12, 0.0

# With negative angle:
rad = math.radians(-rot)
gx = fx + lx * math.cos(rad) - ly * math.sin(rad)
gy = fy + lx * math.sin(rad) + ly * math.cos(rad)
print(f"Negative angle: ({gx:.4f}, {gy:.4f}) -> matches DRC (104.4800, 117.6400)? {abs(gx - 104.48) < 0.001 and abs(gy - 117.64) < 0.001}")

# Let's check C6:
# DRC reported Pad 1 of C6: (111.4900, 101.8300)
# Let's check C6 footprint:
with open('hardware/Mircomouse.kicad_pcb') as f:
    text = f.read()
idx = text.find('"C6"')
fp = text[text.rfind('(footprint', 0, idx):text.find('\n\t)', idx)]
pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', fp)
cfx, cfy, crot = float(pos_m.group(1)), float(pos_m.group(2)), float(pos_m.group(3)) if pos_m.group(3) else 0.0
print("C6 footprint pos:", cfx, cfy, crot)
# Pad 1 is at (-0.95, 0, 90)
plx, ply = -0.95, 0.0
crad = math.radians(-crot)
cgx = cfx + plx * math.cos(crad) - ply * math.sin(crad)
cgy = cfy + plx * math.sin(crad) + ply * math.cos(crad)
print(f"C6 Pad 1 with negative angle: ({cgx:.4f}, {cgy:.4f}) -> matches DRC (111.4900, 101.8300)? {abs(cgx - 111.49) < 0.001 and abs(cgy - 101.83) < 0.001}")
