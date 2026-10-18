import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check all footprints and pads between X=113 and X=122, Y=110 to 130
print("Footprints with pads in X=[113, 122], Y=[110, 130]:")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+).*?\(net\s+"([^"]+)"\)', c, re.DOTALL)
        for p in pads:
            px, py = float(p[1]), float(p[2])
            gx, gy = x + px, y + py
            if 113 <= gx <= 122 and 110 <= gy <= 130:
                print(f"  {ref_m.group(1):6s} pad {p[0]:3s} at ({gx:6.2f}, {gy:6.2f}) net '{p[2]}'")
