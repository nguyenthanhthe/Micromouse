with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    sch = f.read()

import re

idx2 = sch.find('(symbol "Mircomouse:N20_Motor_Encoder"')
if idx2 != -1:
    end2 = sch.find('\n\t\t(symbol', idx2 + 10)
    sch_sym = sch[idx2:end2 if end2 != -1 else idx2+3000]
    print("=== 03_Motor_Drive Embedded N20 Symbol ===")
    for m in re.finditer(r'\(pin\s+\w+\s+\w+\s+.*?\(name\s+"([^"]+)".*?\(number\s+"(\d+)"', sch_sym, re.DOTALL):
        print(f"Pin {m.group(2)}: {m.group(1)}")
else:
    print("Not found in 03_Motor_Drive")
