# In Mircomouse.kicad_pcb:
# For H4:
# Bracket.step: offset = (9, 1.5, 6), rotate = (0, 0, 0)
# N20 motor: offset = (9, 5.5, 11), rotate = (0, 0, 90)
# Let's inspect the position of the bracket center relative to the motor center!

# Motor rotation is 90 deg around Z:
# If motor rotates 90 deg:
# What was along motor X becomes along Y, or vice versa.
# Motor center is at Y = 5.5
# Bracket center is at Y = 1.5
# Difference in Y is: 5.5 - 1.5 = 4.0 mm!
# Where is the gearbox and where is the silver body along the motor length?

with open("hardware/3dmodels/N20 Mini Micro Metall Gear Motor DC 3-6-12V v1.step", "r", errors="ignore") as f:
    text = f.read()

import re
pts = re.findall(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)\s*\)", text)
# find the shaft, gearbox, and motor can along its principal axis
# Let's inspect cylinder axes in N20 step:
cyls = re.finditer(r"CYLINDRICAL_SURFACE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*,\s*([-\d\.eE]+)\s*\)", text)
for c in cyls:
    r = float(c.group(2))
    if r in [1.5, 6.0, 5.0]: # shaft (dia 3mm), motor body (dia 12mm)
        print("Cylinder r =", r)
