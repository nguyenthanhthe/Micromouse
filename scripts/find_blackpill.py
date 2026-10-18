import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Search footprint that has pin VBAT or BOOT0 or BlackPill
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(property\s+"Reference"\s+"([^"]+)".*?\)', text, re.DOTALL):
    c = m.group(0)
    if 'VBAT' in c or 'BOOT0' in c or 'BlackPill' in c or 'MiniF4' in c:
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
        print(f"Module Reference: {m.group(2)}, fp={m.group(1)}, at={at_m.groups() if at_m else 'None'}")
