with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    lines = f.readlines()

in_seg = False
buf = []
for l in lines:
    if '(segment' in l:
        in_seg = True
        buf = [l]
    elif in_seg:
        buf.append(l)
        if l.strip() == ')':
            block = ''.join(buf)
            if 'Net-(J11-+)' in block:
                print(block.strip())
                print('-'*40)
            in_seg = False
