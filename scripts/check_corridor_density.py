import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check all tracks and pads near X in [111, 116], Y in [116, 126]
print("Pads near X in [111, 116], Y in [116, 126]:")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)', c, re.DOTALL)
        for p in pads:
            px, py = float(p[1]), float(p[2])
            # calculate pad pos
            gx, gy = x + px, y + py # approx
            if 111 <= gx <= 118 and 115 <= gy <= 128:
                print(f"  {ref_m.group(1):6s} pad {p[0]} near ({gx:.2f}, {gy:.2f})")

print("\nTracks near X in [111, 116], Y in [116, 126]:")
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, l, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    if (111 <= x1 <= 118 and 115 <= y1 <= 128) or (111 <= x2 <= 118 and 115 <= y2 <= 128):
        print(f"  {net:15s} on {l} (w={w}): ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
