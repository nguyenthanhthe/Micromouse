import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

print("Footprints near Q1 (103 <= X <= 110, 125 <= Y <= 132):")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        if 103 <= x <= 110 and 125 <= y <= 132:
            print(f"  {ref_m.group(1):6s} at ({x:.2f}, {y:.2f})")
            # print pads
            pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+).*?\(net\s+"([^"]+)"\)', c, re.DOTALL)
            for p in pads:
                print(f"    Pad {p[0]:3s} net '{p[2]}'")

print("\nSegments near Q1 (103 <= X <= 110, 125 <= Y <= 132):")
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, l, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    if (103 <= x1 <= 110 and 125 <= y1 <= 132) or (103 <= x2 <= 110 and 125 <= y2 <= 132):
        print(f"  {l} | w={w} | net='{net:15s}' | ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")

print("\nVias near Q1:")
via_pattern = re.compile(r'\(via\s+\(at\s+([-\d.]+)\s+([-\d.]+)\)\s+\(size\s+([-\d.]+)\)\s+\(drill\s+([-\d.]+)\).*?\(net\s+"([^"]+)"\)\)', re.DOTALL)
for m in via_pattern.finditer(text):
    x, y, sz, dr, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), m.group(5)
    if 103 <= x <= 110 and 125 <= y <= 132:
        print(f"  Via at ({x:.2f}, {y:.2f}) size={sz} drill={dr} net='{net}'")
