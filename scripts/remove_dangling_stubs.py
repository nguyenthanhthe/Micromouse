import re
from pathlib import Path

pcb_file = 'hardware/Mircomouse.kicad_pcb'
with open(pcb_file, 'r', encoding='utf-8') as f:
    content = f.read()

seg_block_re = re.compile(
    r'(\t\(segment\s+\(start\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(end\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(width\s+[-0-9\.]+\)\s+\(layer\s+"[^"]+"\)\s+\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)

to_remove = []
for m in seg_block_re.finditer(content):
    block = m.group(1)
    net = m.group(2)
    start_m = re.search(r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)', block)
    end_m = re.search(r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)', block)
    if not (start_m and end_m):
        continue
    x1, y1 = float(start_m.group(1)), float(start_m.group(2))
    x2, y2 = float(end_m.group(1)), float(end_m.group(2))
    length = ((x2-x1)**2 + (y2-y1)**2)**0.5

    # 1. +3V3 dangling stub at (170.8000 mm, 97.9714 mm), length ~0.04mm
    if net == '+3V3' and abs(x1 - 170.8) < 0.1 and abs(y1 - 97.97) < 0.1 and length < 0.1:
        to_remove.append(block)
    # 2. I2C1_SCL dangling stub at (180.7000 mm, 103.1000 mm), length ~0.10mm
    if net == 'I2C1_SCL' and abs(x1 - 180.7) < 0.1 and abs(y1 - 103.1) < 0.1 and length < 0.15:
        to_remove.append(block)

print(f"Removing {len(to_remove)} microscopic dangling stubs...")
new_content = content
for blk in to_remove:
    new_content = new_content.replace(blk, '')

with Path(pcb_file).open('w', encoding='utf-8') as f:
    f.write(new_content)

print("Updated PCB without dangling stubs!")
