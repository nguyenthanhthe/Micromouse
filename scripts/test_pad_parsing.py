import re, math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    c = f.read()

# Parse all footprints
footprints = []
idx = 0
while True:
    pos = c.find('(footprint ', idx)
    if pos == -1:
        break
    depth = 0
    end_pos = pos
    for j in range(pos, len(c)):
        if c[j] == '(':
            depth += 1
        elif c[j] == ')':
            depth -= 1
            if depth == 0:
                end_pos = j + 1
                break
    footprints.append(c[pos:end_pos])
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

    # find each pad block inside fp
    pad_idx = 0
    while True:
        p_start = fp.find('(pad ', pad_idx)
        if p_start == -1:
            break
        p_depth = 0
        p_end = p_start
        for k in range(p_start, len(fp)):
            if fp[k] == '(':
                p_depth += 1
            elif fp[k] == ')':
                p_depth -= 1
                if p_depth == 0:
                    p_end = k + 1
                    break
        pad_block = fp[p_start:p_end]
        pad_idx = p_end

        # extract properties from pad_block
        header_m = re.match(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)', pad_block)
        at_m = re.search(r'\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', pad_block)
        sz_m = re.search(r'\(size\s+([-0-9\.]+)\s+([-0-9\.]+)\)', pad_block)
        lay_m = re.search(r'\(layers\s+([^\)]+)\)', pad_block)
        net_m = re.search(r'\(net\s+"([^"]*)"\)', pad_block)

        if not (header_m and at_m and sz_m and lay_m):
            continue

        pnum = header_m.group(1)
        ptype = header_m.group(2)
        pshape = header_m.group(3)
        lx = float(at_m.group(1))
        ly = float(at_m.group(2))
        prot = float(at_m.group(3)) if at_m.group(3) else 0.0
        sw = float(sz_m.group(1))
        sh = float(sz_m.group(2))
        layers = lay_m.group(1)
        pnet = net_m.group(1) if net_m else ""

        # Global coordinate
        rad = math.radians(rot)
        gx = fx + lx * math.cos(rad) - ly * math.sin(rad)
        gy = fy + lx * math.sin(rad) + ly * math.cos(rad)

        pads.append({
            'ref': ref, 'num': pnum, 'type': ptype, 'shape': pshape,
            'x': gx, 'y': gy, 'w': sw, 'h': sh,
            'radius': max(sw, sh) / 2.0,
            'layers': layers, 'net': pnet
        })

print(f"Correctly parsed {len(pads)} pads!")
nets_with_pads = set(p['net'] for p in pads)
print(f"Pads with non-empty net: {sum(1 for p in pads if p['net'])}")
print("Sample pads:", [(p['ref'], p['num'], p['net'], round(p['x'], 2), round(p['y'], 2)) for p in pads[:10]])
