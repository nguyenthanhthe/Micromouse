import re
from pathlib import Path

pcb_file = 'hardware/Mircomouse.kicad_pcb'
with open(pcb_file, 'r', encoding='utf-8') as f:
    text = f.read()

# 1. Update J7 footprint pads
def update_fp_pads(fp_text, ref):
    # Pad 2 net -> GND
    # Pad 5 net -> +3V3
    # Find pad "2" block
    p2_pos = fp_text.find('(pad "2"')
    if p2_pos != -1:
        p2_end = fp_text.find('\n\t\t)', p2_pos)
        p2_block = fp_text[p2_pos:p2_end+4]
        p2_block_new = re.sub(r'\(net\s+"[^"]*"\)', '(net "GND")', p2_block)
        fp_text = fp_text[:p2_pos] + p2_block_new + fp_text[p2_end+4:]

    p5_pos = fp_text.find('(pad "5"')
    if p5_pos != -1:
        p5_end = fp_text.find('\n\t\t)', p5_pos)
        p5_block = fp_text[p5_pos:p5_end+4]
        p5_block_new = re.sub(r'\(net\s+"[^"]*"\)', '(net "+3V3")', p5_block)
        fp_text = fp_text[:p5_pos] + p5_block_new + fp_text[p5_end+4:]
    return fp_text

for ref in ['J7', 'J8']:
    idx = text.find(f'"{ref}"')
    if idx != -1:
        start = text.rfind('(footprint', 0, idx)
        end = text.find('\n\t)', idx) + 3
        fp = text[start:end]
        fp_new = update_fp_pads(fp, ref)
        text = text[:start] + fp_new + text[end:]

# 2. Update silkscreen text for J7 and J8
# Let's see existing silkscreen texts around J7 and J8
# For J7 (Y approx 112):
# (gr_text "3.3V" (at 118.97 111.919999) ...) -> change to "GND"
# (gr_text "GND" (at 111.0 112.0) ...) -> change to "3.3V"
# For J8 (Y approx 84):
# (gr_text "3.3V" (at 118.312499 84.08) ...) -> change to "GND"
# (gr_text "GND" (at 110.5 84.08) ...) -> change to "3.3V"

# Use regex with coordinates
def replace_gr_text(text, target_content, new_content, cx, cy):
    for m in re.finditer(r'\(gr_text\s+"' + re.escape(target_content) + r'"\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\t\)\n', text):
        x, y = float(m.group(1)), float(m.group(2))
        if abs(x - cx) < 2.0 and abs(y - cy) < 2.0:
            old_block = m.group(0)
            new_block = old_block.replace(f'"{target_content}"', f'"{new_content}"')
            text = text.replace(old_block, new_block, 1)
            print(f"Replaced gr_text '{target_content}' -> '{new_content}' at ({x}, {y})")
            break
    return text

# J7
text = replace_gr_text(text, "3.3V", "GND", 118.97, 111.92)
text = replace_gr_text(text, "GND", "3.3V", 111.0, 112.0)

# J8
text = replace_gr_text(text, "3.3V", "GND", 118.31, 84.08)
text = replace_gr_text(text, "GND", "3.3V", 110.5, 84.08)

with Path(pcb_file).open('w', encoding='utf-8') as f:
    f.write(text)

print("Successfully updated J7 and J8 footprints and silkscreen texts!")
