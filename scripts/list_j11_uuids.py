with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
# Print segments 1..8 of Net-(J11-+)
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"Net-\(J11-\+\)"\)\s+\(uuid\s+"([^"]+)"\)\)', re.DOTALL)

for i, m in enumerate(seg_pattern.finditer(text)):
    print(f"Seg {i+1}: ({m.group(1)}, {m.group(2)}) -> ({m.group(3)}, {m.group(4)}) | uuid: {m.group(7)}")
