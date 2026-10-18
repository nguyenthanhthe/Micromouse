import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

zone_idx = content.find('(zone')
if zone_idx != -1:
    end_zone = content.find('\n\t)', zone_idx)
    # find closing paren
    depth = 0
    for j in range(zone_idx, len(content)):
        if content[j] == '(':
            depth += 1
        elif content[j] == ')':
            depth -= 1
            if depth == 0:
                end_zone = j + 1
                break
    zone_text = content[zone_idx:end_zone]
    print("Existing Zone header & polygon points:")
    lines = zone_text.splitlines()
    for l in lines[:25]:
        print(l)
    print("...")
    for l in lines[-15:]:
        print(l)
