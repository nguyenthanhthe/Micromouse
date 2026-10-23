with open('D:/Users/Admin/Downloads/xe_dua.kicad_sch', 'r', encoding='utf-8') as f:
    sch = f.read()

with open('D:/Users/Admin/Downloads/xe_dua.kicad_pcb', 'r', encoding='utf-8') as f:
    pcb = f.read()

import re

print("=== CHECKING THE 4 UNCONNECTED ITEMS ===")

# 1. SW2 and Net 3v3 / B00T0
print("\n--- 1. SW2 Footprint & Net connections in PCB ---")
idx = pcb.find('"SW2"')
if idx != -1:
    s = pcb.rfind('(footprint', 0, idx)
    e = pcb.find('(footprint', idx + 10)
    print(pcb[s:e if e != -1 else s+2000])

# 2. START Switch in PCB
print("\n--- 2. START Switch (SW1/SW4) in PCB ---")
for sw_name in ['"SW1"', '"SW4"', '"START"']:
    idx = pcb.find(sw_name)
    if idx != -1:
        s = pcb.rfind('(footprint', 0, idx)
        e = pcb.find('(footprint', idx + 10)
        print(f"Match {sw_name}:")
        print(pcb[s:e if e != -1 else s+2000])

# 3. C8 and R1 (NRST)
print("\n--- 3. C8 and R1 (NRST) in PCB ---")
for ref in ['"C8"', '"R1"']:
    idx = pcb.find(ref)
    if idx != -1:
        s = pcb.rfind('(footprint', 0, idx)
        e = pcb.find('(footprint', idx + 10)
        print(f"Match {ref}:")
        print(pcb[s:e if e != -1 else s+1500])

