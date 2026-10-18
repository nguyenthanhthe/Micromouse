import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

idx = 0
footprints = []
while True:
    pos = content.find('(footprint ', idx)
    if pos == -1:
        break
    depth = 0
    end_pos = pos
    for j in range(pos, len(content)):
        if content[j] == '(':
            depth += 1
        elif content[j] == ')':
            depth -= 1
            if depth == 0:
                end_pos = j + 1
                break
    footprints.append(content[pos:end_pos])
    idx = end_pos

targets = ['J2', 'Q1', 'J11', 'SW1', 'U1', 'C3', 'C5', 'C6', 'C15']
for fp in footprints:
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    val_m = re.search(r'\(property\s+"Value"\s+"([^"]+)"', fp)
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    if not ref_m or not pos_m:
        continue
    ref = ref_m.group(1)
    val = val_m.group(1) if val_m else ""
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    
    # Check if reference is in targets or value contains DRV8833 or Buck
    if ref in targets or 'DRV8833' in val or 'Buck' in val:
        print(f"\nFootprint {ref} ({val}) at ({fx:.2f}, {fy:.2f}):")
        for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
            pnum = pad_m.group(1)
            px = fx + float(pad_m.group(4))
            py = fy + float(pad_m.group(5))
            pnet = pad_m.group(6)
            print(f"  Pad {pnum:4s} net={pnet:15s} at ({px:6.2f}, {py:6.2f})")
