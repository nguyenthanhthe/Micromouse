import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    curr = f.read()

def get_zones(text):
    zones = []
    idx = 0
    while True:
        pos = text.find('(zone', idx)
        if pos == -1:
            break
        depth = 0
        end_pos = pos
        for j in range(pos, len(text)):
            if text[j] == '(':
                depth += 1
            elif text[j] == ')':
                depth -= 1
                if depth == 0:
                    end_pos = j + 1
                    break
        zones.append(text[pos:end_pos])
        idx = end_pos
    return zones

curr_z = get_zones(curr)
for i, z in enumerate(curr_z):
    print(f"=== Zone {i} ===")
    print(z[:400])
