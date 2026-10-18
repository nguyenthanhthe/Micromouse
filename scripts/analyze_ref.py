import re
from collections import defaultdict

def analyze(path):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    nets = dict(re.findall(r'\(net\s+(\d+)\s+"([^"]*)"\)', content))

    track_pattern = re.compile(r'\(segment\s+\(start\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(end\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(width\s+([-\d\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+(\d+)\)\)')
    vias_pattern = re.compile(r'\(via\s+.*?\(size\s+([-\d\.]+)\)\s+\(drill\s+([-\d\.]+)\)\s+\(layers\s+"([^"]+)"\s+"([^"]+)"\)\s+\(net\s+(\d+)\)\)')

    track_widths = defaultdict(set)
    track_layers = defaultdict(set)
    track_counts = defaultdict(int)

    for m in track_pattern.finditer(content):
        sx, sy, ex, ey, w, layer, net_id = m.groups()
        net_name = nets.get(net_id, net_id)
        track_widths[net_name].add(float(w))
        track_layers[net_name].add(layer)
        track_counts[net_name] += 1

    via_counts = defaultdict(int)
    for m in vias_pattern.finditer(content):
        size, drill, l1, l2, net_id = m.groups()
        net_name = nets.get(net_id, net_id)
        via_counts[net_name] += 1

    print(f"=== File: {path} ===")
    print(f"Total tracks: {sum(track_counts.values())}, Total vias: {sum(via_counts.values())}")
    for net in sorted(track_widths.keys()):
        print(f"  {net:15s}: width={sorted(track_widths[net])}, layers={sorted(track_layers[net])}, segments={track_counts[net]}, vias={via_counts.get(net, 0)}")

analyze(r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb')
