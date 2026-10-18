import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Check pads in X in [105, 120], Y in [60, 80]
pads = []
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

for fp in footprints:
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    if not ref_m or not pos_m:
        continue
    ref = ref_m.group(1)
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    
    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        pad_num = pad_m.group(1)
        px = fx + float(pad_m.group(4))
        py = fy + float(pad_m.group(5))
        pnet = pad_m.group(6)
        if 105 <= px <= 125 and 60 <= py <= 80:
            print(f"Pad {ref}.{pad_num} net='{pnet}' at ({px:.2f}, {py:.2f})")
