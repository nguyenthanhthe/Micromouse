import re
from pathlib import Path

sch_file = 'hardware/03_Motor_Drive.kicad_sch'
with open(sch_file, 'r', encoding='utf-8') as f:
    text = f.read()

# Replace global_label +3V3 at 212.09 58.42 with GND
# Replace global_label GND at 212.09 66.04 with +3V3
# Replace global_label +3V3 at 212.09 134.62 with GND
# Replace global_label GND at 212.09 142.24 with +3V3

def swap_labels(text):
    # J7 pin 2 (+3V3 -> GND)
    text = re.sub(
        r'(\(global_label\s+)\"\+3V3\"(\s+[\s\S]*?\(at\s+212\.09\s+58\.42\s+0\))',
        r'\1"GND"\2',
        text
    )
    # J7 pin 5 (GND -> +3V3)
    text = re.sub(
        r'(\(global_label\s+)\"GND\"(\s+[\s\S]*?\(at\s+212\.09\s+66\.04\s+0\))',
        r'\1"+3V3"\2',
        text
    )
    # J8 pin 2 (+3V3 -> GND)
    text = re.sub(
        r'(\(global_label\s+)\"\+3V3\"(\s+[\s\S]*?\(at\s+212\.09\s+134\.62\s+0\))',
        r'\1"GND"\2',
        text
    )
    # J8 pin 5 (GND -> +3V3)
    text = re.sub(
        r'(\(global_label\s+)\"GND\"(\s+[\s\S]*?\(at\s+212\.09\s+142\.24\s+0\))',
        r'\1"+3V3"\2',
        text
    )
    return text

new_text = swap_labels(text)
if new_text != text:
    with Path(sch_file).open('w', encoding='utf-8') as f:
        f.write(new_text)
    print("Successfully updated 03_Motor_Drive.kicad_sch labels!")
else:
    print("No changes made. Let's verify patterns.")
