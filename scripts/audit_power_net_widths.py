import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

nets_to_audit = ['+BATT', '+5V0', '+3V3', 'MOT_L_P', 'MOT_L_N', 'MOT_R_P', 'MOT_R_N']

for target_net in nets_to_audit:
    print(f"\n==================== NET: {target_net} ====================")
    segs = []
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        x1, y1, x2, y2, w, lay, net = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
        if net == target_net:
            segs.append((x1, y1, x2, y2, w, lay))
    print(f"Total segments: {len(segs)}")
    widths_count = {}
    for s in segs:
        widths_count[s[4]] = widths_count.get(s[4], 0) + 1
    print("Width distribution:", widths_count)
    # Print segments with width < max_width to see where bottlenecks are
    max_w = max(widths_count.keys()) if widths_count else 0
    bottlenecks = [s for s in segs if s[4] < max_w]
    print(f"Segments narrower than {max_w}mm: {len(bottlenecks)}")
    for b in bottlenecks[:10]:
        print(f"   ({b[0]}, {b[1]}) -> ({b[2]}, {b[3]}) layer={b[5]} w={b[4]}")
