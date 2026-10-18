with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for c in text.split('(footprint '):
    if '(property "Reference" "H1"' in c:
        for m in c.split('(model '):
            print("--- MODEL ---")
            print(m[:300])
