import math
import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Extract Edge.Cuts lines and arcs
lines = re.findall(r'\(gr_line\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layer\s+"Edge\.Cuts"\)', content)
arcs = re.findall(r'\(gr_arc\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(mid\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layer\s+"Edge\.Cuts"\)', content)

# Check point in board
# The board outline has 2 main cutouts:
# 1. Top cutout: X in [111.78, 149.78], cutout down to Y = 67.34.
#    So if 111.78 <= X <= 149.78, Y must be >= 67.34 + margin.
#    Elsewhere (X < 111.78 or X > 149.78), Y >= 58.44 + margin.
# 2. Bottom cutout: X in [111.78, 149.78], cutout up to Y = 131.24.
#    So if 111.78 <= X <= 149.78, Y must be <= 131.24 - margin.
#    Elsewhere (X < 111.78 or X > 149.78), Y <= 139.94 - margin.
# 3. Left edge: X >= 101.14 + margin.
# 4. Right edge: X <= 191.13 - margin.
# 5. Corners are chamfered at 45 degrees.

def is_inside_board(x, y, margin=1.0):
    if x < 101.14 + margin or x > 191.13 - margin:
        return False
    # Check top cutout
    if 111.0 <= x <= 150.0:
        if y < 67.34 + margin or y > 131.24 - margin:
            return False
    else:
        if y < 58.44 + margin or y > 139.94 - margin:
            return False
    # Check top-right chamfer: x + (66.44 - y) <= 191.13...
    if x > 183.0 and y < 66.5:
        # line from (183.13, 58.44) to (191.13, 66.44): y - 58.44 = x - 183.13 => y - x = -124.69
        if (x - y) > (183.13 - 58.44 - margin):
            return False
    if x > 183.0 and y > 131.9:
        # line from (191.13, 131.94) to (183.13, 139.94): x + y <= 323.07
        if (x + y) > (183.13 + 139.94 - margin):
            return False
    return True

print("Testing boundary checker:")
print("Inside DRV8833 (115, 98):", is_inside_board(115, 98))
print("Inside Q1 (108, 120):", is_inside_board(108, 120))
print("Inside Buck (161, 131):", is_inside_board(161, 131))
print("Wheel cutout (114, 63):", is_inside_board(114, 63)) # should be False!
print("Bottom cutout (132, 135):", is_inside_board(132, 135)) # should be False!
