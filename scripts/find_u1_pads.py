import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's search for "B7", "B8", "B9", "5V" in footprints or net labels
# In Mircomouse, U1 is the WeAct BlackPill module footprint
for m in re.finditer(r'\(footprint\s+"([^"]+)".*?\(property\s+"Reference"\s+"U1"(.*?)\n\s+\)', text, re.DOTALL):
    fp_text = m.group(0)
    # find pads with net names or pin names
    pads = re.findall(r'\(pad\s+"([^"]+)"\s+(\w+)\s+(\w+)\s+\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', fp_text)
    # find footprint position
    at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', fp_text[:200])
    print(f"U1 footprint: {m.group(1)} at {at_m.groups()}")
    u_x, u_y, u_rot = float(at_m.group(1)), float(at_m.group(2)), float(at_m.group(3) or 0)
    import math
    rad = math.radians(u_rot)
    for p in pads:
        p_name, p_type, p_shape, px, py = p[0], p[1], p[2], float(p[3]), float(p[4])
        gx = u_x + px * math.cos(rad) - py * math.sin(rad)
        gy = u_y + px * math.sin(rad) + py * math.cos(rad)
        # Check if near Right Motor H1/H2 (Y around 70, X around 120-140)
        # Wait! In the screenshot:
        # Motor is horizontal!
        # Let's print all pads of U1 to see their coordinates!
        if 50 <= gy <= 90:
            print(f"  Pad {p_name:4s}: global ({gx:.2f}, {gy:.2f})")
