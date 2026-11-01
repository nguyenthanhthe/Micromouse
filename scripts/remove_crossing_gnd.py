import re
from pathlib import Path

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Remove any GND segment between 93.55 and 98.35 on B.Cu
text = re.sub(r'\t\(segment\s+\(start\s+181\.15\s+98\.35\)[\s\S]*?\t\)\n', '', text)
text = re.sub(r'\t\(segment\s+\(start\s+181\.25\s+93\.55\)[\s\S]*?\t\)\n', '', text)

with Path('hardware/Mircomouse.kicad_pcb').open('w', encoding='utf-8') as f:
    f.write(text)

print("Removed GND segment on B.Cu near XSHUT_2.")
