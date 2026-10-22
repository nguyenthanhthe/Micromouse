import re

# In Mircomouse.kicad_pcb:
# (model "${KIPRJMOD}/3dmodels/N20_Spacer_6mm.step"
#     (offset (xyz 9 0 0))
#     (scale (xyz 1 1 1))
#     (rotate (xyz -0 -0 -180))
# )

# When rotated 180 around Z:
# (x, y, z) -> (-x, -y, z)
# offset: (x+9, y+0, z+0)
# So if original was X in [-12.3, 12.3], Y in [-20.0, 3.3], Z in [-12.0, 6.0]
# Rotated: X in [-12.3, 12.3], Y in [-3.3, 20.0], Z in [-12.0, 6.0]
# Offset +9: X in [-3.3, 21.3], Y in [-3.3, 20.0]

# What is the actual shape of N20_Spacer_6mm?
with open("hardware/3dmodels/N20_Spacer_6mm.step", "r", errors="ignore") as f:
    text = f.read()

# Let's inspect planes in N20_Spacer_6mm
planes = re.findall(r"PLANE\s*\(\s*'[^']*'\s*,\s*#(\d+)\s*\)", text)
print(f"Planes in spacer: {len(planes)}")
