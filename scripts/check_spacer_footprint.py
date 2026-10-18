import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Check box for Right Motor: X in [117, 144], Y in [66, 96]
# Check box for Left Motor: X in [117, 144], Y in [103, 133]

def check_box(name, x_min, x_max, y_min, y_max):
    print(f"\n=== Checking {name}: X=[{x_min}, {x_max}], Y=[{y_min}, {y_max}] ===")
    # Check footprints
    fps = re.finditer(r'\(footprint\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?.*?\n\s+\(property\s+"Reference"\s+"([^"]+)"', text, re.DOTALL)
    for m in fps:
        ref = m.group(5)
        x = float(m.group(2))
        y = float(m.group(3))
        if x_min <= x <= x_max and y_min <= y <= y_max:
            if ref not in ['H1', 'H2', 'H3', 'H4']:
                print(f"  Footprint inside box: {ref} at ({x:.2f}, {y:.2f})")

    # Check tracks on F.Cu
    tracks = re.findall(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"F\.Cu"\)\s+\(net\s+(\d+)\)', text)
    count = 0
    for x1, y1, x2, y2, w, net in tracks:
        x1, y1, x2, y2 = float(x1), float(y1), float(x2), float(y2)
        if (x_min <= x1 <= x_max and y_min <= y1 <= y_max) or (x_min <= x2 <= x_max and y_min <= y2 <= y_max):
            count += 1
            if count <= 5:
                print(f"  F.Cu track net {net}: ({x1:.2f}, {y1:.2f}) -> ({x2:.2f}, {y2:.2f})")
    print(f"  Total F.Cu segments in box: {count}")

check_box("Right Motor Area", 117.0, 144.0, 66.0, 96.0)
check_box("Left Motor Area", 117.0, 144.0, 102.0, 133.0)
