with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    lines = f.readlines()

found = 0
for i, l in enumerate(lines[50:]):
    if 'Edge.Cuts' in l:
        print(f"Line {i+51}: {l.strip()}")
        found += 1
        for k in range(max(0, i+51-5), min(len(lines), i+51+6)):
            print(f"  {k+1}: {lines[k].strip()}")
        print('='*40)
        if found >= 3:
            break
