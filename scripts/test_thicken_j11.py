import re
import subprocess
from pathlib import Path

# Let's test thickening Net-(J11-+) to 0.8mm (except pad entry if needed)
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's see all segments of Net-(J11-+)
def replace_width(match):
    # m.group(0) is full segment
    seg = match.group(0)
    # replace width 0.2 with width 0.8
    new_seg = re.sub(r'\(width\s+0\.2\)', '(width 0.8)', seg)
    return new_seg

seg_pattern = re.compile(r'\(segment[^\)]*?\(layer\s+"F\.Cu"\)\s+\(net\s+"Net-\(J11-\+\)"\)[^\)]*?\)', re.DOTALL)
# Or match line by line in segment block
lines = text.splitlines()
in_j11_seg = False
seg_start_idx = -1
modified_lines = list(lines)

for i, l in enumerate(lines):
    if '(segment' in l:
        seg_start_idx = i
    if '(net "Net-(J11-+)")' in l:
        # inside J11 segment, let's find the width line in this segment
        for j in range(seg_start_idx, i + 3):
            if '(width 0.2)' in modified_lines[j]:
                modified_lines[j] = modified_lines[j].replace('(width 0.2)', '(width 0.8)')
                print(f"Changed line {j+1}: {lines[j]} -> {modified_lines[j]}")

with Path('hardware/Mircomouse_test_width.kicad_pcb').open('w', encoding='utf-8') as f:
    f.write('\n'.join(modified_lines))

print("Saved hardware/Mircomouse_test_width.kicad_pcb")

# Run DRC on test board
cmd = ["C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc", "--output", "drc_test.json", "--format", "json", "hardware/Mircomouse_test_width.kicad_pcb"]
res = subprocess.run(cmd, capture_output=True, text=True)
print("DRC output:")
print(res.stdout)
print(res.stderr)
