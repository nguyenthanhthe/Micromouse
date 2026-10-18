with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    lines = f.readlines()

print(f"Total lines: {len(lines)}")
for i, l in enumerate(lines):
    if '"H1"' in l or '"H2"' in l or '"H3"' in l or '"H4"' in l:
        print(f"Line {i+1}: {l.strip()}")
        for j in range(max(0, i-5), min(len(lines), i+15)):
            print(f"  {j+1}: {lines[j].rstrip()}")
        break

for i, l in enumerate(lines):
    if '(segment' in l or '(via' in l:
        print(f"First track/via at line {i+1}: {l.strip()}")
        for j in range(i, min(len(lines), i+5)):
            print(f"  {j+1}: {lines[j].rstrip()}")
        break

for i, l in enumerate(lines):
    if '(net ' in l:
        print(f"First net at line {i+1}: {l.strip()}")
        for j in range(i, min(len(lines), i+10)):
            print(f"  {j+1}: {lines[j].rstrip()}")
        break
