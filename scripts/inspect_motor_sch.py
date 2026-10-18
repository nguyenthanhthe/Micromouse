with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# Find all pins and net connections for J7 and J8
print("=== 03_Motor_Drive connections ===")
for l in text.splitlines():
    if any(k in l for k in ['MOT_L', 'MOT_R', 'ENC_L', 'ENC_R', 'J7', 'J8']):
        print(l)
