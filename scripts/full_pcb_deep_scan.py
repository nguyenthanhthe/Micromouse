import re
import math
import json

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

print("="*60)
print("1. CHECKING TRACES NEAR BOARD EDGE (EDGE CLEARANCE)")
print("="*60)
# Edge cuts bounding box or lines
import re

# Find any line or arc or poly on Edge.Cuts
print("Edge.Cuts elements:")
for m in re.finditer(r'\((gr_\w+|fp_\w+)\s+.*?(layer\s+"Edge\.Cuts")', text, re.DOTALL):
    elem_str = text[m.start():m.start()+400]
    # find closing paren
    print(elem_str[:elem_str.find('\n\t)')+4])
    print('-'*30)
    break


print("\n" + "="*60)
print("2. CHECKING J7 & J8 SILKSCREEN VS MOTOR NETS")
print("="*60)
# Check silkscreen labels around J7 and J8
silk_texts = re.findall(r'\(gr_text\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)\s+\(layer\s+"F\.SilkS"\)', text, re.DOTALL)
for t, x, y in silk_texts:
    x, y = float(x), float(y)
    if (105 <= x <= 125) and (75 <= y <= 86 or 108 <= y <= 116):
        print(f"  Silk text '{t:8s}' at ({x:.2f}, {y:.2f})")

print("\n" + "="*60)
print("3. CHECKING ALL POWER NET RESISTANCES / BOTTLE NECKS")
print("="*60)
# Scan segments per net
seg_pattern = re.findall(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)', text)
power_nets = ['+BATT', 'Net-(J11-+)', '+5V0', '+3V3', 'MOT_L_P', 'MOT_L_N', 'MOT_R_P', 'MOT_R_N']

for pnet in power_nets:
    p_segs = [s for s in seg_pattern if s[6] == pnet]
    total_len = 0
    widths = {}
    for s in p_segs:
        x1, y1, x2, y2, w, l = float(s[0]), float(s[1]), float(s[2]), float(s[3]), float(s[4]), s[5]
        length = math.sqrt((x2-x1)**2 + (y2-y1)**2)
        total_len += length
        widths[w] = widths.get(w, 0) + length
    print(f"Net {pnet:15s}: Total length = {total_len:6.2f} mm | Segments = {len(p_segs):2d}")
    for w, length in sorted(widths.items()):
        print(f"    width {w:.2f} mm: {length:6.2f} mm ({length/total_len*100:5.1f}%)")
