with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

idx = text.find('"Reference" "J10"')
if idx != -1:
    start = text.rfind('(footprint', 0, idx)
    end = text.find('\n\t)', idx)
    print(text[start:start+2500])

with open('hardware/05_User_Interface.kicad_sch', 'r', encoding='utf-8') as f:
    sch = f.read()
idx2 = sch.find('"Reference" "J10"')
if idx2 != -1:
    s = sch.rfind('(symbol', 0, idx2)
    print("=== Schematic J10 ===")
    print(sch[s:s+1500])
