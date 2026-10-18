with open('hardware/Mircomouse.pretty/Mircomouse.kicad_sym', 'r', encoding='utf-8') as f:
    text = f.read()

import re

symbols = re.findall(r'\(symbol "([^"]+)"', text)
print("Symbols in library:", symbols)

# Check inside 02_MCU_Socket.kicad_sch for lib_symbols
with open('hardware/02_MCU_Socket.kicad_sch', 'r', encoding='utf-8') as f:
    sch = f.read()

symbols_sch = re.findall(r'\(symbol "([^"]+)"', sch)
print("Symbols in schematic lib_symbols:", symbols_sch)

# Look for pin names of U1 in schematic
for m in re.finditer(r'\(pin\s+\w+\s+\w+\s+.*?\(name\s+"([^"]+)".*?\(number\s+"(\d+)"', sch, re.DOTALL):
    print(f"Pin {int(m.group(2)):2d}: {m.group(1)}")

