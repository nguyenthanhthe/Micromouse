import re

with open('hardware/Mircomouse_ORIGINAL_BACKUP.kicad_pcb', 'r', encoding='utf-8') as f:
    orig = f.read()

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    curr = f.read()

def parse_segs(text):
    res = []
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]*)"\)', text):
        res.append((float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)))
    return res

orig_s = parse_segs(orig)
curr_s = parse_segs(curr)

print(f"Original segments: {len(orig_s)}, Current segments: {len(curr_s)}")

# Let's inspect the DRC report electrical errors:
with open('Mircomouse-drc.rpt', 'r', encoding='utf-8') as f:
    drc = f.read()

errors = []
for line in drc.split('\n'):
    if line.startswith('[') and not line.startswith('[lib_footprint') and not line.startswith('[silk') and not line.startswith('[text'):
        errors.append(line)

print("Unique electrical error types:", set(e.split(':')[0] for e in errors))
print(f"Total electrical errors: {len(errors)}")
for e in errors[:25]:
    print(" ", e)
