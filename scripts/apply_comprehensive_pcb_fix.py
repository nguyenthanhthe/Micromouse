import re
import math
import uuid
from pathlib import Path

pcb_file = Path('hardware/Mircomouse.kicad_pcb').resolve()
_REPO = Path(__file__).resolve().parents[1]
if not pcb_file.is_relative_to(_REPO):
    raise SystemExit(f'pcb path escapes the repository: {pcb_file}')
with open(pcb_file, 'r', encoding='utf-8') as f:
    content = f.read()

print("1. Updating Encoder footprints J7 & J8: Pad 2 -> GND, Pad 5 -> +3V3...")
def update_fp(fp_text):
    # Pad 2 net -> GND
    p2_pos = fp_text.find('(pad "2"')
    if p2_pos != -1:
        p2_end = fp_text.find('\n\t\t)', p2_pos)
        p2_b = fp_text[p2_pos:p2_end+4]
        p2_b_new = re.sub(r'\(net\s+"[^"]*"\)', '(net "GND")', p2_b)
        fp_text = fp_text[:p2_pos] + p2_b_new + fp_text[p2_end+4:]
    # Pad 5 net -> +3V3
    p5_pos = fp_text.find('(pad "5"')
    if p5_pos != -1:
        p5_end = fp_text.find('\n\t\t)', p5_pos)
        p5_b = fp_text[p5_pos:p5_end+4]
        p5_b_new = re.sub(r'\(net\s+"[^"]*"\)', '(net "+3V3")', p5_b)
        fp_text = fp_text[:p5_pos] + p5_b_new + fp_text[p5_end+4:]
    return fp_text

for ref in ['J7', 'J8']:
    idx = content.find(f'"{ref}"')
    if idx != -1:
        start = content.rfind('(footprint', 0, idx)
        end = content.find('\n\t)', idx) + 3
        fp = content[start:end]
        fp_new = update_fp(fp)
        content = content[:start] + fp_new + content[end:]

# Update silkscreen text for J7 and J8
def replace_gr_text(text, target, new_t, cx, cy):
    for m in re.finditer(r'\(gr_text\s+"' + re.escape(target) + r'"\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\t\)\n', text):
        x, y = float(m.group(1)), float(m.group(2))
        if abs(x - cx) < 2.0 and abs(y - cy) < 2.0:
            old_b = m.group(0)
            new_b = old_b.replace(f'"{target}"', f'"{new_t}"')
            text = text.replace(old_b, new_b, 1)
            break
    return text

content = replace_gr_text(content, "3.3V", "GND", 118.97, 111.92)
content = replace_gr_text(content, "GND", "3.3V", 111.47, 112.03)
content = replace_gr_text(content, "3.3V", "GND", 118.31, 84.08)
content = replace_gr_text(content, "GND", "3.3V", 110.81, 84.08)

print("2. Removing old/awkward segments...")
# Remove old J7_P2 track to +3V3
content = re.sub(r'\t\(segment\s+\(start\s+118\.6\s+110\.1\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+117\.4\s+108\.9\)[\s\S]*?\t\)\n', '', content)

# Remove diagonal +5V0 segments under Buck module J12
content = re.sub(r'\t\(segment\s+\(start\s+154\.8\s+123\.757423\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+166\.458977\s+135\.4164\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+154\.8\s+121\.5\)[\s\S]*?\(end\s+154\.8\s+123\.757423\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+154\.8\s+121\.5\)[\s\S]*?\(end\s+153\.1\s+119\.8\)[\s\S]*?\t\)\n', '', content)

# Remove old thin segments on +5V0 top corridor above H1/H2
content = re.sub(r'\t\(segment\s+\(start\s+152\.25\s+68\.15\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+153\.3\s+67\.1\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+156\.7\s+67\.1\)[\s\S]*?\t\)\n', '', content)
content = re.sub(r'\t\(segment\s+\(start\s+110\.43\s+68\.15\)[\s\S]*?\t\)\n', '', content)

# Remove old motor segments so we can replace them with clean uniform 0.80mm highways
motor_nets = ['MOT_L_P', 'MOT_L_N', 'MOT_R_P', 'MOT_R_N']
for mnet in motor_nets:
    content = re.sub(r'\t\(segment[\s\S]*?\(net\s+"' + mnet + r'"\)[\s\S]*?\t\)\n', '', content)

print("3. Adding clean, professional routes for Power and Motors...")
new_segments = []

def make_seg(x1, y1, x2, y2, w, layer, net):
    u = str(uuid.uuid4())
    return (
        f"\t(segment\n"
        f"\t\t(start {x1:.6f} {y1:.6f})\n"
        f"\t\t(end {x2:.6f} {y2:.6f})\n"
        f"\t\t(width {w:.2f})\n"
        f"\t\t(layer \"{layer}\")\n"
        f"\t\t(net \"{net}\")\n"
        f"\t\t(uuid \"{u}\")\n"
        f"\t)\n"
    )

# --- +3V3 to J7 Pad 5 and J8 Pad 5 ---
# J7 Pad 5 (112.65, 110.10) to +3V3 line at (112.65, 111.40)
new_segments.append(make_seg(112.65, 110.10, 112.65, 111.40, 0.50, "F.Cu", "+3V3"))
# J8 Pad 5 (112.14, 81.71) to +3V3 line at (112.14, 79.30)
new_segments.append(make_seg(112.14, 81.71, 112.14, 79.30, 0.50, "F.Cu", "+3V3"))

# --- +5V0 clean top corridor above H1/H2 at uniform 0.60mm ---
# From (110.43, 68.15) straight across at Y=68.15 to (156.0, 68.15)
new_segments.append(make_seg(110.43, 68.15, 156.00, 68.15, 0.60, "F.Cu", "+5V0"))
# Turn 45 deg from (156.0, 68.15) to (156.85, 69.00)
new_segments.append(make_seg(156.00, 68.15, 156.85, 69.00, 0.60, "F.Cu", "+5V0"))
# Connect to via at (158.60, 69.00)
new_segments.append(make_seg(156.85, 69.00, 158.60, 69.00, 0.60, "F.Cu", "+5V0"))

# --- MOT_L_N: J2 pin 5 (105.60, 97.06) to J7 pad 6 (110.65, 110.10) at uniform 0.80mm ---
# Exits pad 5 at 45 deg into wide channel at X=108.80
new_segments.append(make_seg(105.60, 97.06, 108.80, 100.26, 0.80, "F.Cu", "MOT_L_N"))
# Straight down channel along X=108.80 to Y=108.25
new_segments.append(make_seg(108.80, 100.26, 108.80, 108.25, 0.80, "F.Cu", "MOT_L_N"))
# 45 deg into J7 pad 6 (110.65, 110.10)
new_segments.append(make_seg(108.80, 108.25, 110.65, 110.10, 0.80, "F.Cu", "MOT_L_N"))

# --- MOT_L_P: J2 pin 3 (105.60, 94.52) to J7 pad 1 (120.65, 110.10) at uniform 0.80mm ---
# Exits pad 3 at 45 deg to X=112.50, Y=101.42
new_segments.append(make_seg(105.60, 94.52, 112.50, 101.42, 0.80, "F.Cu", "MOT_L_P"))
# Goes down to Y=102.20
new_segments.append(make_seg(112.50, 101.42, 112.50, 102.20, 0.80, "F.Cu", "MOT_L_P"))
# 45 deg into J7 pad 1 (120.65, 110.10)
new_segments.append(make_seg(112.50, 102.20, 120.40, 110.10, 0.80, "F.Cu", "MOT_L_P"))
new_segments.append(make_seg(120.40, 110.10, 120.65, 110.10, 0.80, "F.Cu", "MOT_L_P"))

# --- MOT_R_N: J2 pin 9 (105.60, 102.14) to J8 pad 6 (110.14, 81.71) at uniform 0.80mm ---
# Exits pad 9 left at 45 deg into empty corridor at X=104.20
new_segments.append(make_seg(105.60, 102.14, 104.20, 100.74, 0.80, "F.Cu", "MOT_R_N"))
# Straight north along X=104.20 up to Y=87.65
new_segments.append(make_seg(104.20, 100.74, 104.20, 87.65, 0.80, "F.Cu", "MOT_R_N"))
# 45 deg into J8 pad 6 (110.14, 81.71)
new_segments.append(make_seg(104.20, 87.65, 110.14, 81.71, 0.80, "F.Cu", "MOT_R_N"))

# --- MOT_R_P: J2 pin 7 (105.60, 99.60) to J8 pad 1 (120.14, 81.71) at uniform 0.80mm ---
# Exits pad 7 left at 45 deg into outer corridor at X=102.60
new_segments.append(make_seg(105.60, 99.60, 102.60, 96.60, 0.80, "F.Cu", "MOT_R_P"))
# Straight north along X=102.60 up to Y=86.20
new_segments.append(make_seg(102.60, 96.60, 102.60, 86.20, 0.80, "F.Cu", "MOT_R_P"))
# 45 deg to Y=80.30, X=108.50
new_segments.append(make_seg(102.60, 86.20, 108.50, 80.30, 0.80, "F.Cu", "MOT_R_P"))
# Horizontal along Y=80.30 to X=118.73
new_segments.append(make_seg(108.50, 80.30, 118.73, 80.30, 0.80, "F.Cu", "MOT_R_P"))
# 45 deg into J8 pad 1 (120.14, 81.71)
new_segments.append(make_seg(118.73, 80.30, 120.14, 81.71, 0.80, "F.Cu", "MOT_R_P"))

# Insert new segments
insert_pos = content.find('(segment')
content = content[:insert_pos] + "".join(new_segments) + content[insert_pos:]

with pcb_file.open('w', encoding='utf-8') as f:
    f.write(content)

print("Successfully applied clean power highways and motor routes!")
