import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Parse all footprints and their exact pads
footprints = []
idx = 0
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

pads = []
for fp in footprints:
    pos_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', fp)
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp)
    if not pos_m or not ref_m:
        continue
    fx = float(pos_m.group(1))
    fy = float(pos_m.group(2))
    rot = float(pos_m.group(3)) if pos_m.group(3) else 0.0
    ref = ref_m.group(1)

    for pad_m in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)\s+\(size\s+([-0-9\.]+)\s+([-0-9\.]+)\)[\s\S]*?\(layers\s+([^\)]+)\)[\s\S]*?(?:\(net\s+"([^"]*)"\))?', fp):
        pnum = pad_m.group(1)
        ptype = pad_m.group(2) # smd, thru_hole, np_thru_hole
        pshape = pad_m.group(3)
        lx = float(pad_m.group(4))
        ly = float(pad_m.group(5))
        prot = float(pad_m.group(6)) if pad_m.group(6) else 0.0
        sw = float(pad_m.group(7))
        sh = float(pad_m.group(8))
        layers = pad_m.group(9)
        pnet = pad_m.group(10) if pad_m.group(10) else ""

        # Rotate pad offset if fp or pad rotated
        rad = math.radians(rot)
        gx = fx + lx * math.cos(rad) - ly * math.sin(rad)
        gy = fy + lx * math.sin(rad) + ly * math.cos(rad)

        pads.append({
            'ref': ref, 'num': pnum, 'x': gx, 'y': gy,
            'w': sw, 'h': sh, 'radius': max(sw, sh) / 2.0,
            'type': ptype, 'layers': layers, 'net': pnet
        })

print(f"Parsed {len(pads)} total pads.")

# 2. Parse all segments (excluding newly added thermal vias for now)
seg_re = re.compile(
    r'(\t\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\t\)\n)',
    re.MULTILINE
)

segments = []
for m in seg_re.finditer(content):
    segments.append({
        'block': m.group(1),
        'x1': float(m.group(2)), 'y1': float(m.group(3)),
        'x2': float(m.group(4)), 'y2': float(m.group(5)),
        'w': float(m.group(6)), 'layer': m.group(7),
        'net': m.group(8)
    })

print(f"Parsed {len(segments)} segments.")

# 3. Parse original vias (the first 141 vias)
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

all_vias = []
for m in via_re.finditer(content):
    all_vias.append({
        'x': float(m.group(1)), 'y': float(m.group(2)),
        'size': float(m.group(3)), 'drill': float(m.group(4)),
        'net': m.group(7)
    })

# Keep original 141 vias
orig_vias = all_vias[:141]
print(f"Original vias: {len(orig_vias)}")
