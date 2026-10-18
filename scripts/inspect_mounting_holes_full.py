with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

for ref in ['H1', 'H2', 'H3', 'H4']:
    idx = text.find(f'"Reference" "{ref}"')
    if idx != -1:
        start = text.rfind('(footprint', 0, idx)
        end = text.find('\n\t)', idx)
        print(f"=== Mounting Hole {ref} ===")
        print(text[start:start+1000])
