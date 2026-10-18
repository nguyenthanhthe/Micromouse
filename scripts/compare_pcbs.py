import re

def parse_kicad_pcb(path):
    with open(path, 'r', encoding='utf-8', errors='ignore') as f:
        content = f.read()
    
    # Extract nets
    nets = dict(re.findall(r'\(net\s+(\d+)\s+"([^"]*)"\)', content))
    
    # Extract footprints with positions
    # (footprint "..." (layer "...") ... (at x y [rot]) ... (fp_text reference "REF" ...))
    fps = {}
    fp_pattern = re.compile(r'\(footprint\s+"([^"]+)"\s+.*?\(at\s+([-\d\.]+)\s+([-\d\.]+)(?:\s+([-\d\.]+))?\).*?\(fp_text\s+reference\s+"([^"]+)"', re.DOTALL)
    for m in fp_pattern.finditer(content):
        lib_id, x, y, rot, ref = m.groups()
        fps[ref] = {
            'lib_id': lib_id,
            'x': float(x),
            'y': float(y),
            'rot': float(rot) if rot else 0.0
        }
        
    return {
        'nets': nets,
        'footprints': fps,
        'segments_count': content.count('(segment'),
        'vias_count': content.count('(via'),
        'zones_count': content.count('(zone')
    }

cur = parse_kicad_pcb('hardware/Mircomouse.kicad_pcb')
ref = parse_kicad_pcb(r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb')

print('--- SUMMARY ---')
print(f"Current: {len(cur['footprints'])} footprints, {cur['segments_count']} segments, {cur['vias_count']} vias, {cur['zones_count']} zones")
print(f"Reference: {len(ref['footprints'])} footprints, {ref['segments_count']} segments, {ref['vias_count']} vias, {ref['zones_count']} zones")

cur_refs = set(cur['footprints'].keys())
ref_refs = set(ref['footprints'].keys())

print(f"\nFootprints in both: {len(cur_refs & ref_refs)}")
print(f"Only in Current: {cur_refs - ref_refs}")
print(f"Only in Reference: {ref_refs - cur_refs}")

print("\nPosition differences for common footprints:")
diffs = []
for r in sorted(cur_refs & ref_refs):
    c_pos = cur['footprints'][r]
    r_pos = ref['footprints'][r]
    dx = c_pos['x'] - r_pos['x']
    dy = c_pos['y'] - r_pos['y']
    drot = c_pos['rot'] - r_pos['rot']
    if abs(dx) > 0.01 or abs(dy) > 0.01 or abs(drot) > 0.01:
        diffs.append((r, dx, dy, drot, c_pos, r_pos))

print(f"Number of moved footprints: {len(diffs)}")

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    cur_text = f.read()
with open(r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb', 'r', encoding='utf-8') as f:
    ref_text = f.read()

print('\nCur zones:')
for m in re.finditer(r'\(zone\s+.*?\(net\s+(\d+)\)\s+\(net_name\s+"([^"]+)"\)\s+\(layers\s+([^\)]+)\)', cur_text, re.DOTALL):
    print(' ', m.groups())

print('\nRef zones:')
for m in re.finditer(r'\(zone\s+.*?\(net\s+(\d+)\)\s+\(net_name\s+"([^"]+)"\)\s+\(layers\s+([^\)]+)\)', ref_text, re.DOTALL):
    print(' ', m.groups())

# Compare nets
cur_nets = set(cur['nets'].values())
ref_nets = set(ref['nets'].values())
print('\nNets only in Current:', cur_nets - ref_nets)
print('Nets only in Reference:', ref_nets - cur_nets)

