import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Find footprints and pads with net UART1_TX, UART1_RX, +5V0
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
    ref = ref_m.group(1) if ref_m else "unknown"
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    fx = float(pos_m.group(1)) if pos_m else 0.0
    fy = float(pos_m.group(2)) if pos_m else 0.0
    
    # Check pads in footprint
    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        pad_num = pad_m.group(1)
        px = fx + float(pad_m.group(4))
        py = fy + float(pad_m.group(5))
        pnet = pad_m.group(6)
        if pnet in ['UART1_TX', 'UART1_RX', '+5V0'] and px < 115 and py < 75:
            print(f"Footprint {ref} Pad {pad_num} net={pnet} at ({px:.2f}, {py:.2f})")

# Also check pads near (145.9, 87.4) and (145.9, 89.9)
for fp in footprints:
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    ref = ref_m.group(1) if ref_m else "unknown"
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)', fp)
    fx = float(pos_m.group(1)) if pos_m else 0.0
    fy = float(pos_m.group(2)) if pos_m else 0.0
    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        pad_num = pad_m.group(1)
        px = fx + float(pad_m.group(4))
        py = fy + float(pad_m.group(5))
        pnet = pad_m.group(6)
        if pnet in ['UART1_TX', 'UART1_RX']:
            print(f"MCU/other Pad {ref}.{pad_num} net={pnet} at ({px:.2f}, {py:.2f})")
