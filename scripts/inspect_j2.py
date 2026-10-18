with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find J2 connections
idx = text.find('"Reference" "J2"')
if idx != -1:
    start = text.rfind('(symbol', 0, idx)
    end = text.find('(symbol', idx)
    print("=== J2 Symbol ===")
    print(text[start:start+1500])

# Find pins and net labels around J2
print("\n=== Pins in 03_Motor_Drive ===")
for m in re.finditer(r'\(pin "([^"]+)".*?\(uuid "([^"]+)"\)', text):
    print(m.groups())
