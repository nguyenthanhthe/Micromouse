import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

seg_re = re.compile(
    r'\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

print("--- All segments for UART1_TX ---")
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    net = m.group(7)
    layer = m.group(6)
    w = float(m.group(5))
    if net == 'UART1_TX':
        print(f"  {layer} ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")

print("\n--- All segments for UART1_RX ---")
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    net = m.group(7)
    layer = m.group(6)
    w = float(m.group(5))
    if net == 'UART1_RX':
        print(f"  {layer} ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")

print("\n--- All segments for +5V0 ---")
for m in seg_re.finditer(content):
    x1, y1 = float(m.group(1)), float(m.group(2))
    x2, y2 = float(m.group(3)), float(m.group(4))
    net = m.group(7)
    layer = m.group(6)
    w = float(m.group(5))
    if net == '+5V0':
        print(f"  {layer} ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
