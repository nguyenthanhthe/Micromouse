import re

# In Mircomouse.kicad_pcb:
# For H4:
# Bracket.step: offset (xyz 9 1.5 6)
# N20 Mini Micro Metall Gear Motor DC 3-6-12V v1.step: offset (xyz 9 5.5 11), rotate (xyz -0 -0 90)
# N20_Spacer_6mm.step: offset (xyz 9 0 0)

# Let's inspect the STEP model of N20 motor to see its parts, colors, and dimensions
with open("hardware/3dmodels/N20 Mini Micro Metall Gear Motor DC 3-6-12V v1.step", "r", errors="ignore") as f:
    n20_text = f.read()

# find colors in N20 step file: COLOUR_RGB
colors = re.findall(r"COLOUR_RGB\s*\(\s*'([^']*)'\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)", n20_text)
print("Colors in N20 step file:")
for c in set(colors):
    print(c)
