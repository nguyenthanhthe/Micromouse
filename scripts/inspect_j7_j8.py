with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

import re

for ref in ['J7', 'J8']:
    idx = text.find(f'"Reference" "{ref}"')
    if idx != -1:
        start = text.rfind('(symbol', 0, idx)
        # print up to 1500 chars
        print(f"=== Schematic Symbol {ref} ===")
        print(text[start:start+1200])

# Check library symbol
with open('hardware/Mircomouse.pretty/Mircomouse.kicad_sym', 'r', encoding='utf-8') as f:
    sym_text = f.read()

idx = sym_text.find('(symbol "N20_Motor_Encoder"')
if idx != -1:
    print("=== Library Symbol N20_Motor_Encoder ===")
    print(sym_text[idx:idx+1500])
