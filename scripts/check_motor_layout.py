with open('hardware/Mircomouse.kicad_pcb', encoding='utf-8') as f:
    text = f.read()

import re

for ref in ['H1', 'H2', 'H3', 'H4', 'J7', 'J8']:
    idx = text.find(f'"Reference" "{ref}"')
    if idx != -1:
        at_m = re.search(r'\(at\s+([-\d\.]+)\s+([-\d\.]+)', text[idx-200:idx+50])
        print(ref, at_m.groups() if at_m else 'None')
