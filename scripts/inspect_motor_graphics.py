import re

with open("hardware/Mircomouse.kicad_pcb", "r", encoding="utf-8") as f:
    text = f.read()

# Let's search for any gr_*, fp_*, zone, text near (110 <= x <= 150) and (60 <= y <= 80 or 120 <= y <= 140)
# Let's find all graphic shapes in the whole PCB
# gr_line, gr_rect, gr_arc, gr_poly, etc.
shapes = re.findall(r"\((gr_\w+)\s+[\s\S]*?\n\t\)", text)
print(f"Total gr_ shapes: {len(shapes)}")

# Let's parse each gr_ shape and its layer and coordinates
for m in re.finditer(r"\((gr_\w+)[\s\S]*?\n\t\)", text):
    s = m.group(0)
    layer_m = re.search(r'\(layer\s+"([^"]+)"\)', s)
    layer = layer_m.group(1) if layer_m else "unknown"
    coords = [float(x) for x in re.findall(r'\(xy\s+([-\d\.]+)\s+([-\d\.]+)\)', s)]
    pts = [(coords[i], coords[i+1]) for i in range(0, len(coords), 2)]
    
    # check if any pt is in motor area: x in [110, 150]
    in_motor_area = False
    for px, py in pts:
        if 110 <= px <= 150 and ((55 <= py <= 85) or (115 <= py <= 145)):
            in_motor_area = True
            break
    if in_motor_area:
        print(f"GR {m.group(1)} on {layer}: {pts[:4]}...")

# Also check gr_text
for m in re.finditer(r"\(gr_text\s+[\s\S]*?\n\t\)", text):
    s = m.group(0)
    print("GR_TEXT:", s.strip().replace("\n", " "))
