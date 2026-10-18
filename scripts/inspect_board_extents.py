import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Find Edge.Cuts
# gr_line or gr_rect or gr_arc
edge_lines = re.findall(r'\(gr_line\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layer\s+"Edge\.Cuts"\)', content)
print(f"Edge.Cuts lines found: {len(edge_lines)}")
xs = []
ys = []
for p in edge_lines:
    xs.extend([float(p[0]), float(p[2])])
    ys.extend([float(p[1]), float(p[3])])

if xs and ys:
    print(f"Board Extents: X=[{min(xs):.2f}, {max(xs):.2f}], Y=[{min(ys):.2f}, {max(ys):.2f}]")
    print(f"Board Dimensions: Width={max(xs)-min(xs):.2f}mm, Height={max(ys)-min(ys):.2f}mm")

# Check all traces of +5V0, UART1_TX, UART1_RX
seg_re = re.compile(
    r'\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

print("\n--- All segments for +5V0, UART1_TX, UART1_RX in Y-range [65, 76] ---")
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    net = m.group(7)
    layer = m.group(6)
    w = float(m.group(5))
    if net in ['+5V0', 'UART1_TX', 'UART1_RX']:
        if min(y1, y2) < 76 and max(y1, y2) > 65:
            print(f"  {net:10s} {layer:5s} w={w}mm: ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
