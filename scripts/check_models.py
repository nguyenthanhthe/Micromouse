with open(r'hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8', errors='ignore') as f:
    lines = f.readlines()

current_fp = []
in_fp = False
for line in lines:
    if line.strip().startswith('(footprint '):
        in_fp = True
        current_fp = [line]
    elif in_fp:
        current_fp.append(line)
        if line.startswith('  )'):
            in_fp = False
            fp_text = ''.join(current_fp)
            for ref in ['J3', 'J4', 'J5', 'J6', 'H1', 'H2', 'H3', 'H4']:
                if f'(property "Reference" "{ref}"' in fp_text:
                    print(f"=== {ref} ===")
                    for l in current_fp:
                        if '(model ' in l or '(at ' in l or 'offset' in l:
                            print(l.strip())
