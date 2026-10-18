with open('hardware/Mircomouse.pretty/Mircomouse.kicad_sym', 'r', encoding='utf-8') as f:
    lib = f.read()

with open('hardware/Mircomouse.kicad_sch', 'r', encoding='utf-8') as f:
    sch = f.read()

import re

# Find N20_Motor_Encoder in library
idx = lib.find('(symbol "N20_Motor_Encoder"')
end = lib.find('\n  (symbol', idx + 10)
lib_sym = lib[idx:end if end != -1 else idx+3000]

# Find N20_Motor_Encoder in schematic lib_symbols
idx2 = sch.find('(symbol "Mircomouse:N20_Motor_Encoder"')
end2 = sch.find('\n    (symbol', idx2 + 10)
sch_sym = sch[idx2:end2 if end2 != -1 else idx2+3000]

print("=== Library N20 Symbol ===")
for m in re.finditer(r'\(pin\s+\w+\s+\w+\s+.*?\(name\s+"([^"]+)".*?\(number\s+"(\d+)"', lib_sym, re.DOTALL):
    print(f"Pin {m.group(2)}: {m.group(1)}")

print("\n=== Schematic Embedded N20 Symbol ===")
for m in re.finditer(r'\(pin\s+\w+\s+\w+\s+.*?\(name\s+"([^"]+)".*?\(number\s+"(\d+)"', sch_sym, re.DOTALL):
    print(f"Pin {m.group(2)}: {m.group(1)}")
