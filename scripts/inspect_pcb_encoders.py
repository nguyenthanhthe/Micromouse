import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for ref in ['J7', 'J8']:
    idx = text.find(f'"{ref}"')
    if idx != -1:
        start = text.rfind('(footprint', 0, idx)
        end = text.find('\n\t)', idx)
        fp = text[start:end]
        print(f"=== PCB Footprint {ref} ===")
        # Print position and rotation
        pos_m = re.search(r'\(at\s+[-0-9\.]+\s+[-0-9\.]+(?:\s+[-0-9\.]+)?\)', fp)
        print("At:", pos_m.group(0) if pos_m else "None")
        # Print silkscreen texts
        for t in re.finditer(r'\(fp_text[^\)]+\)|(property\s+"Reference"[^\)]+\))', fp):
            print("  ", t.group(0))
        # Print pads
        for p in re.finditer(r'\(pad\s+"([^"]+)"[^\)]*\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
            print(f"   Pad {p.group(1)} at ({p.group(2)}, {p.group(3)}) net={p.group(4)}")
