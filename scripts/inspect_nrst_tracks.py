with open('D:/Users/Admin/Downloads/xe_dua.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# find segments or vias with net 36 "NRST"
print("=== TRACKS ON NET NRST ===")
for seg in re.finditer(r'\(segment\s+[^\)]+\(net\s+36\)[^\)]*\)', text):
    print(seg.group(0))

for via in re.finditer(r'\(via\s+[^\)]+\(net\s+36\)[^\)]*\)', text):
    print(via.group(0))
