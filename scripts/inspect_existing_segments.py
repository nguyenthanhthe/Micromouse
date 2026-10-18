import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Find segments for Net-(J11-+) and Net-(Q1-G)
for net in ['Net-(J11-+)', 'Net-(Q1-G)']:
    print(f"=== Segments for {net} ===")
    matches = re.findall(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"' + re.escape(net) + r'"\)', text)
    for m in matches:
        print(f"  {m[4]}mm on {m[5]}: ({m[0]}, {m[1]}) -> ({m[2]}, {m[3]})")
