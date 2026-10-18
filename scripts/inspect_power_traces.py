import re
import math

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

power_nets = ['+BATT', 'Net-(J11-+)', 'MOT_L_P', 'MOT_L_N', 'MOT_R_P', 'MOT_R_N', '+5V0', '+3V3']

by_net = {}
for m in seg_re.finditer(content):
    net = m.group(7)
    if net in power_nets:
        x1, y1 = float(m.group(1)), float(m.group(2))
        x2, y2 = float(m.group(3)), float(m.group(4))
        w = float(m.group(5))
        layer = m.group(6)
        by_net.setdefault(net, []).append({'seg': (x1, y1, x2, y2), 'w': w, 'layer': layer})

print("Summary of Power Nets:")
for net, segs in sorted(by_net.items()):
    tot_len = sum(math.hypot(s['seg'][2]-s['seg'][0], s['seg'][3]-s['seg'][1]) for s in segs)
    widths = set(s['w'] for s in segs)
    layers = set(s['layer'] for s in segs)
    print(f"  {net:15s}: {len(segs):2d} segments, total len = {tot_len:6.1f}mm, widths = {widths}, layers = {layers}")
