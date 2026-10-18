with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

for c in text.split('(footprint '):
    if '(property "Reference" "SW1"' in c:
        print("=== SW1 FOOTPRINT ===")
        print(c[:800])
