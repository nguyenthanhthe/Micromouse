import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    content = f.read()

# Inspect Edge.Cuts entities
arcs = re.findall(r'(\(gr_arc\s+[\s\S]*?\(layer\s+"Edge\.Cuts"\)[\s\S]*?\))', content)
print(f"Edge.Cuts arcs: {len(arcs)}")
for a in arcs:
    print(" ", a.replace("\n", " ").replace("\t", " "))

lines = re.findall(r'(\(gr_line\s+[\s\S]*?\(layer\s+"Edge\.Cuts"\)[\s\S]*?\))', content)
print(f"Edge.Cuts lines: {len(lines)}")
for l in lines:
    print(" ", l.replace("\n", " ").replace("\t", " "))

# Inspect J10 pads
idx = content.find('Reference" "J10"')
if idx != -1:
    # find enclosing footprint
    start_fp = content.rfind('(footprint ', 0, idx)
    end_fp = content.find('\n\t)', idx)
    print("\nFootprint J10:")
    fp_text = content[start_fp:end_fp+3]
    for pad in re.finditer(r'\(pad\s+"([^"]*)"\s+([a-z_]+)\s+([a-z_]+)\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)', fp_text):
        print(f"  Pad {pad.group(1)} at ({pad.group(4)}, {pad.group(5)}) type={pad.group(2)} {pad.group(3)}")
