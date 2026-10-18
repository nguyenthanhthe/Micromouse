import re

def analyze_j7_j8_tracks(path):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    # Find position of J7 and J8
    # J7: Pad 1..6
    # J8: Pad 1..6
    # Let's find footprint J7 and J8 position
    j7_m = re.search(r'\(footprint\s+"[^"]+".*?\(at\s+([-\d\.]+)\s+([-\d\.]+)(?:\s+([-\d\.]+))?\).*?\(fp_text\s+reference\s+"J7"', content, re.DOTALL)
    j8_m = re.search(r'\(footprint\s+"[^"]+".*?\(at\s+([-\d\.]+)\s+([-\d\.]+)(?:\s+([-\d\.]+))?\).*?\(fp_text\s+reference\s+"J8"', content, re.DOTALL)

    print("J7 at:", j7_m.groups() if j7_m else "Not found")
    print("J8 at:", j8_m.groups() if j8_m else "Not found")

    # Let's inspect all segments and vias near J7 and J8
    # Specifically, segments with net '+3V3' (net 3) and 'GND' (net 1) near J7 (x~112.65, y~110.1) and J8 (x~112.14, y~81.71)
    track_pattern = re.compile(r'\(segment\s+\(start\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(end\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(width\s+([-\d\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+(\d+)\)\)')
    vias_pattern = re.compile(r'\(via\s+\(at\s+([-\d\.]+)\s+([-\d\.]+)\)\s+\(size\s+([-\d\.]+)\)\s+\(drill\s+([-\d\.]+)\)\s+\(layers\s+"([^"]+)"\s+"([^"]+)"\)\s+\(net\s+(\d+)\)\)')

    nets = dict(re.findall(r'\(net\s+(\d+)\s+"([^"]*)"\)', content))

    print("\n--- Tracks connected to J7 pads ---")
    for m in track_pattern.finditer(content):
        sx, sy, ex, ey, w, layer, net_id = m.groups()
        sx, sy, ex, ey = float(sx), float(sy), float(ex), float(ey)
        # Check distance to J7 (around x=112.65, y=103..115)
        if 108 < sx < 116 and 100 < sy < 118:
            print(f"  Track {nets.get(net_id)}: ({sx},{sy}) -> ({ex},{ey}), w={w}, layer={layer}")

    print("\n--- Tracks connected to J8 pads ---")
    for m in track_pattern.finditer(content):
        sx, sy, ex, ey, w, layer, net_id = m.groups()
        sx, sy, ex, ey = float(sx), float(sy), float(ex), float(ey)
        # Check distance to J8 (around x=112.14, y=75..88)
        if 108 < sx < 116 and 75 < sy < 88:
            print(f"  Track {nets.get(net_id)}: ({sx},{sy}) -> ({ex},{ey}), w={w}, layer={layer}")

analyze_j7_j8_tracks(r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb')
