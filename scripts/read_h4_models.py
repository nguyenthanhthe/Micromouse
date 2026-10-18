with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for c in text.split('(footprint '):
    if '(property "Reference" "H4"' in c:
        for m in c.split('(model '):
            print("--- H4 MODEL ---")
            print(m[:300])
