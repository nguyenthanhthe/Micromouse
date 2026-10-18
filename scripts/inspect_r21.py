import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

def show_fp(ref):
    idx = text.find(f'"Reference" "{ref}"')
    if idx == -1: return
    start = text.rfind('(footprint', 0, idx)
    end = text.find('\n\t)', idx)
    fp_text = text[start:end+1000]
    print(f"=== {ref} ===")
    for m in re.finditer(r'\(pad\s+"([^"]+)".*?\(net\s+"([^"]+)"\)', fp_text, re.DOTALL):
        print(f"Pad {m.group(1)}: {m.group(2)}")
        # print position inside pad
        pad_str = m.group(0)
        at_m = re.search(r'\(at\s+([-\d.]+)\s+([-\d.]+)(?:\s+([-\d.]+))?\)', pad_str)
        if at_m:
            print(f"  local at: {at_m.groups()}")

show_fp("R21")
show_fp("Q1")


