import re

# Let's inspect micro-metal-gearmotor-extended-with-1086-bracket.step as well!
with open("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step", "r", errors="ignore") as f:
    text1086 = f.read()

colors1086 = re.findall(r"COLOUR_RGB\s*\(\s*'([^']*)'\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)", text1086)
print("Colors in micro-metal-gearmotor-extended-with-1086-bracket.step:")
for c in set(colors1086):
    print(c)
