import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's inspect J11 and Q1 positions
for c in text.split('(footprint '):
    if '(property "Reference" "J11"' in c or '(property "Reference" "Q1"' in c:
        ref = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', c).group(1)
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', c[:300])
        print(f"{ref} at {at_m.groups()}")

# Let's see the route of Net-(J11-+)
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"Net-\(J11-\+\)"\)', re.DOTALL)
for m in seg_pattern.finditer(text):
    print(f"Segment: ({m.group(1)}, {m.group(2)}) -> ({m.group(3)}, {m.group(4)}) on {m.group(6)}")
