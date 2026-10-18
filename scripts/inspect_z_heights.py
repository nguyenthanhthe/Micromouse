with open('hardware/Mircomouse.kicad_pcb', encoding='utf-8') as f:
    text = f.read()

for ref in ['H1', 'H4', 'SENS1', 'SENS2']:
    idx = text.find(f'"Reference" "{ref}"')
    if idx != -1:
        start = text.rfind('(footprint ', 0, idx)
        p = 0
        end = start
        for i in range(start, len(text)):
            if text[i] == '(': p += 1
            elif text[i] == ')':
                p -= 1
                if p == 0:
                    end = i + 1
                    break
        block = text[start:end]
        print(f"=== {ref} ===")
        in_model = False
        for line in block.splitlines():
            if '(model ' in line:
                in_model = True
                print("  ", line.strip())
            elif in_model:
                print("  ", line.strip())
                if line.strip() == ')':
                    in_model = False
