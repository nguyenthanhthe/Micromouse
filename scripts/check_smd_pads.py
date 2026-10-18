import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for ref in ['C6', 'C3', 'R7', 'R11']:
    idx = text.find(f'"{ref}"')
    if idx != -1:
        start = text.rfind('(footprint', 0, idx)
        end = text.find('\n\t)', idx)
        fp = text[start:end]
        print(f"=== {ref} ===")
        for pad_m in re.finditer(r'\(pad\s+"[^"]+"[^\)]+\)', fp):
            print(" ", pad_m.group(0))
