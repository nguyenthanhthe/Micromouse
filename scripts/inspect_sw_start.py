with open('D:/Users/Admin/Downloads/xe_dua.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# find switch near (101.5, 118)
for fp in re.finditer(r'\(footprint\s+"[^\"]+"', text):
    s = fp.start()
    e = text.find('(footprint', s + 10)
    chunk = text[s:e if e != -1 else s + 3000]
    if 'SW_Push' in chunk or '"start"' in chunk:
        print("--- FOOTPRINT ---")
        for line in chunk.splitlines()[:25]:
            print(line)
        for pad in re.finditer(r'\(pad\s+"([0-9]+)"[^\)]+\(net\s+([0-9]+)\s+"([^"]+)"\)', chunk):
            print(f"  Pad {pad.group(1)}: {pad.group(3)}")
