with open('D:/Users/Admin/Downloads/xe_dua.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
print("=== NET DEFINITIONS ===")
for m in re.finditer(r'\(net\s+([0-9]+)\s+"([^"]*NRST[^"]*)"\)', text):
    print(m.group(0))

for m in re.finditer(r'\(net\s+([0-9]+)\s+"([^"]*start[^"]*)"\)', text):
    print(m.group(0))

for m in re.finditer(r'\(net\s+([0-9]+)\s+"([^"]*B00T0[^"]*)"\)', text):
    print(m.group(0))

for m in re.finditer(r'\(net\s+([0-9]+)\s+"([^"]*IR1[^"]*)"\)', text):
    print(m.group(0))
