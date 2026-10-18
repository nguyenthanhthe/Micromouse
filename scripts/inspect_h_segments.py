import re
import math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

seg_re = re.compile(
    r'(\(segment\s+'
    r'\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+'
    r'\(width\s+([-0-9\.]+)\)\s+'
    r'\(layer\s+"([^"]+)"\)\s+'
    r'\(net\s+"([^"]*)"\)[\s\S]*?\))',
    re.MULTILINE
)

def dist_point_to_seg(px, py, x1, y1, x2, y2):
    dx = x2 - x1
    dy = y2 - y1
    if dx == 0 and dy == 0:
        return math.hypot(px - x1, py - y1)
    t = ((px - x1) * dx + (py - y1) * dy) / (dx * dx + dy * dy)
    t = max(0.0, min(1.0, t))
    cx = x1 + t * dx
    cy = y1 + t * dy
    return math.hypot(px - cx, py - cy)

holes = {
    'H1': (121.54, 70.30),
    'H2': (139.70, 70.25),
    'H3': (139.68, 128.38),
    'H4': (121.60, 128.21)
}

for ref, (hx, hy) in holes.items():
    print(f"\nSegments near {ref} at ({hx}, {hy}):")
    for m in seg_re.finditer(content):
        full_expr = m.group(1)
        x1, y1 = float(m.group(2)), float(m.group(3))
        x2, y2 = float(m.group(4)), float(m.group(5))
        w = float(m.group(6))
        layer = m.group(7)
        net = m.group(8)
        d = dist_point_to_seg(hx, hy, x1, y1, x2, y2)
        if d < 3.5:
            print(f"  net='{net}' layer={layer} dist={d:.3f}mm ({x1},{y1}) -> ({x2},{y2})")
            print(f"    Raw: {repr(full_expr[:80])}")
