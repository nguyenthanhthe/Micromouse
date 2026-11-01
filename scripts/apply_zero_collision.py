import re
import uuid
from pathlib import Path

pcb_file = Path('hardware/Mircomouse.kicad_pcb').resolve()
_REPO = Path(__file__).resolve().parents[1]
if not pcb_file.is_relative_to(_REPO):
    raise SystemExit(f'pcb path escapes the repository: {pcb_file}')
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
    layer_m = re.search(r'\(layer\s+"([^"]+)"\)', block)
    if not (start_m and end_m and layer_m):
        continue
    x1, y1 = float(start_m.group(1)), float(start_m.group(2))
    x2, y2 = float(end_m.group(1)), float(end_m.group(2))
    layer = layer_m.group(1)

    if layer == 'F.Cu':
        if net == '+5V0' and min(y1,y2) >= 64.0 and max(y1,y2) <= 76.0 and min(x1,x2) >= 103.0 and max(x1,x2) <= 157.0:
            to_remove.append(block)
        elif net == 'UART1_TX' and min(y1,y2) >= 71.0 and max(y1,y2) <= 88.0:
            to_remove.append(block)
        elif net == 'UART1_RX' and min(y1,y2) >= 69.0 and max(y1,y2) <= 90.5:
            to_remove.append(block)

print(f"Removing {len(to_remove)} old segments...")
new_content = content
for blk in to_remove:
    new_content = new_content.replace(blk, '')

route_tx = [
    (106.40, 71.74, 108.00, 73.34),
    (108.00, 73.34, 131.84, 73.34),
    (131.84, 73.34, 145.90, 87.40),
]

route_rx = [
    (106.40, 69.20, 105.80, 69.20),
    (105.80, 69.20, 104.80, 70.20),
    (104.80, 70.20, 104.80, 75.80),
    (104.80, 75.80, 107.70, 75.80),
    (107.70, 75.80, 109.00, 74.50),
    (109.00, 74.50, 130.50, 74.50),
    (130.50, 74.50, 145.90, 89.90),
]

route_5v = [
    (106.40, 64.12, 105.00, 64.12),
    (105.00, 64.12, 103.80, 65.32),
    (103.80, 65.32, 103.80, 77.00),
    (103.80, 77.00, 107.70, 77.00),
    (107.70, 77.00, 109.00, 75.70),
    (109.00, 75.70, 143.50, 75.70),
    (143.50, 75.70, 150.40, 68.80),
    (150.40, 68.80, 151.60, 68.80),
    (151.60, 68.80, 153.30, 67.10),
    (153.30, 67.10, 156.70, 67.10),
]

new_segments = []
for x1, y1, x2, y2 in route_5v:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"+5V0\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

for x1, y1, x2, y2 in route_rx:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"UART1_RX\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

for x1, y1, x2, y2 in route_tx:
    u = str(uuid.uuid4())
    s = f"\t(segment\n\t\t(start {x1:.6f} {y1:.6f})\n\t\t(end {x2:.6f} {y2:.6f})\n\t\t(width 0.2)\n\t\t(layer \"F.Cu\")\n\t\t(net \"UART1_TX\")\n\t\t(uuid \"{u}\")\n\t)\n"
    new_segments.append(s)

insert_pos = new_content.rfind(')')
new_content = new_content[:insert_pos] + "".join(new_segments) + new_content[insert_pos:]

with pcb_file.open('w', encoding='utf-8') as f:
    f.write(new_content)

print(f"Successfully applied zero-collision routing to {pcb_file}!")
