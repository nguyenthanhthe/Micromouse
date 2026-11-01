import re
import uuid
from pathlib import Path

pcb_file = Path('hardware/Mircomouse.kicad_pcb').resolve()
_REPO = Path(__file__).resolve().parents[1]
if not pcb_file.is_relative_to(_REPO):
    raise SystemExit(f'pcb path escapes the repository: {pcb_file}')
with open(pcb_file, 'r', encoding='utf-8') as f:
    content = f.read()

# Original segments to remove:
# 1. +5V0 segments between J10 (106.4, 64.1) and (156.7, 67.1):
#    (106.40, 64.10) -> (111.10, 68.80)
#    (111.10, 68.80) -> (151.60, 68.80)
#    (151.60, 68.80) -> (153.30, 67.10)
#    (153.30, 67.10) -> (156.70, 67.10)

# 2. UART1_TX segments:
#    (145.90, 87.40) -> (130.30, 71.80)
#    (130.30, 71.80) -> (106.50, 71.80)
#    and any small stub to (106.40, 71.74)

# 3. UART1_RX segments:
#    (145.90, 89.90) -> (128.90, 72.90)
#    (128.90, 72.90) -> (105.90, 72.90)
#    (105.90, 72.90) -> (105.30, 72.30)
#    (105.30, 72.30) -> (105.30, 71.20)
#    (105.30, 71.20) -> (106.40, 70.10)
#    (106.40, 70.10) -> (106.40, 69.20)

seg_block_re = re.compile(r'(\t\(segment\s+\(start\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(end\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(width\s+[-0-9\.]+\)\s+\(layer\s+"[^"]+"\)\s+\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)', re.MULTILINE)

to_remove = []
for m in seg_block_re.finditer(content):
    block = m.group(1)
    net = m.group(2)
    start_m = re.search(r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)', block)
    end_m = re.search(r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)', block)
    layer_m = re.search(r'\(layer\s+"([^"]+)"\)', block)
    if not (start_m and end_m and layer_m):
        continue
    x1, y1 = float(start_m.group(1)), float(start_m.group(2))
    x2, y2 = float(end_m.group(1)), float(end_m.group(2))
    layer = layer_m.group(1)

    if layer == 'F.Cu':
        if net == '+5V0' and min(y1,y2) >= 64.0 and max(y1,y2) <= 69.0 and min(x1,x2) >= 106.0 and max(x1,x2) <= 157.0:
            to_remove.append(block)
        elif net == 'UART1_TX' and min(y1,y2) >= 71.0 and max(y1,y2) <= 88.0:
            to_remove.append(block)
        elif net == 'UART1_RX' and min(y1,y2) >= 69.0 and max(y1,y2) <= 90.0:
            to_remove.append(block)

print(f"Found {len(to_remove)} segments to replace.")

# Remove them from content
new_content = content
for blk in to_remove:
    new_content = new_content.replace(blk, '')

# New segments definitions
new_segments = []

# +5V0
# (106.40, 64.12) -> (108.28, 66.00) -> (155.60, 66.00) -> (156.70, 67.10)
new_5v = [
    (106.40, 64.12, 108.28, 66.00),
    (108.28, 66.00, 155.60, 66.00),
    (155.60, 66.00, 156.70, 67.10),
]
for x1, y1, x2, y2 in new_5v:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"+5V0\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

# UART1_TX
# J10.5 is at (106.40, 71.74)
# (106.40, 71.74) -> (108.00, 73.34) -> (131.84, 73.34) -> (145.90, 87.40)
new_tx = [
    (106.40, 71.74, 108.00, 73.34),
    (108.00, 73.34, 131.84, 73.34),
    (131.84, 73.34, 145.90, 87.40),
]
for x1, y1, x2, y2 in new_tx:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"UART1_TX\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

# UART1_RX
# J10.4 is at (106.40, 69.20)
# (106.40, 69.20) -> (106.40, 70.10) -> (105.30, 71.20) -> (105.30, 73.80) -> (106.00, 74.50) -> (130.50, 74.50) -> (145.90, 89.90)
new_rx = [
    (106.40, 69.20, 106.40, 70.10),
    (106.40, 70.10, 105.30, 71.20),
    (105.30, 71.20, 105.30, 73.80),
    (105.30, 73.80, 106.00, 74.50),
    (106.00, 74.50, 130.50, 74.50),
    (130.50, 74.50, 145.90, 89.90),
]
for x1, y1, x2, y2 in new_rx:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"UART1_RX\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

# Insert new segments before the closing parenthesis
insert_pos = new_content.rfind(')')
new_content = new_content[:insert_pos] + "".join(new_segments) + new_content[insert_pos:]

with pcb_file.open('w', encoding='utf-8') as f:
    f.write(new_content)

print(f"Successfully replaced segments and updated {pcb_file}!")
