with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"Net-\(J11-\+\)"\)', re.DOTALL)

for m in seg_pattern.finditer(text):
    print(f"Segment: ({m.group(1)}, {m.group(2)}) -> ({m.group(3)}, {m.group(4)}) | width: {m.group(5)} | layer: {m.group(6)}")
