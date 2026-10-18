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

via_re = re.compile(
    r'\(via\s+'
    r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(size\s+([-0-9\.]+)\)\s+'
    r'\(drill\s+([-0-9\.]+)\)\s+'
    r'\(layers\s+"([^"]+)"\s+"([^"]+)"\)\s+'
    r'(?:\(free\)\s+)?'
    r'\(net\s+"([^"]*)"\)',
    re.MULTILINE
)

vias = []
for m in via_re.finditer(content):
    vias.append({
        'x': float(m.group(1)), 'y': float(m.group(2)),
        'size': float(m.group(3)), 'drill': float(m.group(4)),
        'l1': m.group(5), 'l2': m.group(6),
        'net': m.group(7)
    })

gnd_vias = [v for v in vias if v['net'] == 'GND']
sig_vias = [v for v in vias if v['net'] != 'GND']

print(f"GND Vias ({len(gnd_vias)}):")
for v in gnd_vias:
    print(f"  at ({v['x']:.2f}, {v['y']:.2f})")

print(f"\nSignal Vias ({len(sig_vias)}):")
for v in sig_vias:
    # Find distance to closest GND via
    min_d = min(math.hypot(v['x'] - gv['x'], v['y'] - gv['y']) for gv in gnd_vias) if gnd_vias else 999.0
    if min_d > 10.0:
        print(f"  Via for '{v['net']}' at ({v['x']:.2f}, {v['y']:.2f}) is {min_d:.2f}mm from nearest GND via")

# Check B.Cu segments length and nets
bcu_segs = []
for m in seg_re.finditer(content):
    if m.group(6) == 'B.Cu':
        bcu_segs.append({
            'x1': float(m.group(1)), 'y1': float(m.group(2)),
            'x2': float(m.group(3)), 'y2': float(m.group(4)),
            'w': float(m.group(5)), 'net': m.group(7)
        })

print(f"\nTotal B.Cu Segments: {len(bcu_segs)}")
bcu_by_net = {}
for s in bcu_segs:
    bcu_by_net.setdefault(s['net'], []).append(s)

for net, seglist in sorted(bcu_by_net.items(), key=lambda x: len(x[1]), reverse=True):
    tot_len = sum(math.hypot(s['x2']-s['x1'], s['y2']-s['y1']) for s in seglist)
    print(f"  Net '{net}': {len(seglist)} segs, total length = {tot_len:.1f} mm")
