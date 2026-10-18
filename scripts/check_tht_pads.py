import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check all through-hole pads near X in [102, 109], Y in [110, 130]
print("Through-hole pads in corridor X=[102, 109], Y=[110, 130]:")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        fx, fy = float(at_m.group(1)), float(at_m.group(2))
        frot = float(at_m.group(3) or 0)
        # find thru_hole pads
        th_pads = re.findall(r'\(pad\s+"([^"]+)"\s+thru_hole\s+\w+\s+\(at\s+([-\d.]+)\s+([-\d.]+)\).*?\(net\s+"([^"]+)"\)', c, re.DOTALL)
        for p in th_pads:
            px, py = float(p[1]), float(p[2])
            import math
            rad = math.radians(frot)
            gx = fx + px * math.cos(rad) - py * math.sin(rad)
            gy = fy + px * math.sin(rad) + py * math.cos(rad)
            if 102 <= gx <= 109 and 110 <= gy <= 130:
                print(f"  {ref_m.group(1):6s} pad {p[0]:3s} at ({gx:.2f}, {gy:.2f}) net '{p[3]}'")
