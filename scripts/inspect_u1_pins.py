with open('hardware/02_MCU_Socket.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find U1 symbol pins and labels
print("=== U1 Pin Connections in 02_MCU_Socket.kicad_sch ===")
# Look for pin definitions and labels
matches = re.finditer(r'\(pin\s+"(\d+)".*?\(name\s+"([^"]+)"', text, re.DOTALL)
for m in matches:
    pnum = m.group(1)
    pname = m.group(2)
    # Find what label or wire is at this pin
    print(f"Pin {pnum:2s}: {pname}")
