import re

def inspect_pads(path, refs=['J7', 'J8']):
    with open(path, 'r', encoding='utf-8') as f:
        content = f.read()

    nets = dict(re.findall(r'\(net\s+(\d+)\s+"([^"]*)"\)', content))

    for ref in refs:
        print(f"\n--- {ref} in {path} ---")
        pattern = re.compile(rf'\(footprint\s+"[^"]+".*?\(fp_text\s+reference\s+"{ref}".*?\n\)', re.DOTALL)
        m = pattern.search(content)
        if not m:
            print(f"Footprint {ref} not found!")
            continue
        fp_block = m.group(0)
        pad_pattern = re.compile(r'\(pad\s+"?(\w+)"?\s+([^\s]+)\s+([^\s]+)\s+\(at\s+([-\d\.]+)\s+([-\d\.]+).*?\(net\s+(\d+)\s+"([^"]*)"\)')
        for pm in pad_pattern.finditer(fp_block):
            pnum, ptype, pshape, px, py, net_id, net_name = pm.groups()
            print(f"  Pad {pnum}: at ({px}, {py}), net={net_name} (id {net_id})")

inspect_pads(r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb')
