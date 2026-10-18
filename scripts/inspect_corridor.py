import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's inspect J11 Pin 1 and Q1 Pin 2, and all nearby tracks and pads
# J11 pin 1: (104.8675, 111.1125)
# Q1 pin 2: at (104.64, 128.9), pin 2 is at relative (-0.9375, 0.95, 180) -> (104.64 + 0.9375, 128.9 - 0.95) = (105.5775, 127.95)
# R21 pin 2: at (107.99, 128.92, -90), pin 2 is at relative (0.825, 0, 270) -> (107.99, 128.92 + 0.825) = (107.99, 129.745)

print("=== Footprints in corridor X=[100, 116], Y=[110, 132] ===")
for c in text.split('(footprint '):
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c)
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
    if ref_m and at_m:
        x, y = float(at_m.group(1)), float(at_m.group(2))
        if 100 <= x <= 116 and 110 <= y <= 132:
            print(f"Footprint {ref_m.group(1):8s} at ({x:6.2f}, {y:6.2f})")
            # print pads
            pads = re.findall(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+).*?\(net\s+"([^"]+)"\)', c, re.DOTALL)
            for p in pads:
                print(f"   Pad {p[0]:4s} at relative ({p[1]}, {p[2]}) net '{p[3]}'")

print("\n=== All tracks in corridor X=[100, 116], Y=[110, 132] ===")
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, l, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    if (100 <= x1 <= 116 and 110 <= y1 <= 132) or (100 <= x2 <= 116 and 110 <= y2 <= 132):
        print(f"  {l} | w={w:.2f} | net='{net:15s}' | ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
