import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

points_to_check = [
    (115.7, 109.5), # +3V3
    (189.4, 108.6), # +3V3
    (167.1, 116.0), # +5V0
    (161.6, 121.5), # +5V0
    (112.5, 101.3), # MOT_L_P
    (106.7, 106.2), # MOT_L_N
    (106.7, 99.0),  # MOT_L_N
    (102.9, 118.6), # +BATT
    (102.9, 110.0), # +BATT
    (144.7, 120.9), # +3V3
    (189.2, 108.8), # +3V3
    (152.5, 84.1),  # +3V3
    (144.7, 114.3), # +3V3
    (109.7, 110.7), # +3V3
    (110.4, 111.4), # +3V3
    (117.4, 108.9), # +3V3
    (189.2, 107.7), # +3V3
    (189.2, 106.3), # +3V3
    (182.3, 72.8),  # +3V3
    (116.3, 108.9), # +3V3
    (119.7, 81.7),  # MOT_R_P
    (104.5, 100.2), # MOT_R_N
    (104.5, 87.3),  # MOT_R_N
]

for px, py in points_to_check:
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
        if (abs(x1 - px) < 0.05 and abs(y1 - py) < 0.05) or (abs(x2 - px) < 0.05 and abs(y2 - py) < 0.05):
            print(f"Pt ({px}, {py}): net={net} w={w} ({x1},{y1}) -> ({x2},{y2})")
            break
