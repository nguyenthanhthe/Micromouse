with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# Let's find all segments of Net-(J11-+) with line numbers
lines = text.splitlines()
for i, l in enumerate(lines):
    if '(net "Net-(J11-+)")' in l:
        print(f"Line {i+1}:")
        for j in range(max(0, i-6), min(len(lines), i+3)):
            print(f"  {lines[j]}")
