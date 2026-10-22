import re

with open("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Let's inspect the bounding box of each component in micro-metal-gearmotor-extended-with-1086-bracket
# Let's check how the bracket is placed relative to the motor in Assem1 or micro-metal-gearmotor-extended-with-1086-bracket
# Let's check the length of the gearbox (brass) vs the bracket
print("Searching for product definitions in micro-metal-gearmotor-extended-with-1086-bracket.step:")
prods = re.findall(r"PRODUCT_DEFINITION\s*\(\s*'[^']*'\s*,\s*'([^']*)'[\s\S]*?\)", text)
print(prods)
