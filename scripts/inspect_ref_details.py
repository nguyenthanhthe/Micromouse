import re

ref_pcb = r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb'
with open(ref_pcb, 'r', encoding='utf-8') as f:
    text = f.read()

m = re.search(r'\t\(segment[\s\S]*?\t\)\n', text)
if m:
    print("Found segment:\n", m.group(0))

# Also print zone sample
m_z = re.search(r'\t\(zone[\s\S]*?\(net\s+"([^"]+)"\)[\s\S]*?\t\)\n', text)
if m_z:
    print("Found zone:\n", m_z.group(0)[:600])

# Collect all segment widths and nets
widths = {}
for m in re.finditer(r'\(segment\s+\(start\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(end\s+[-0-9\.]+\s+[-0-9\.]+\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
    w = float(m.group(1))
    lay = m.group(2)
    net = m.group(3)
    if net not in widths:
        widths[net] = set()
    widths[net].add(w)

print(f"Total nets with segments: {len(widths)}")
for net in sorted(widths.keys()):
    print(f"  {net:35s}: {sorted(list(widths[net]))}")
