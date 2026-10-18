with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# In PCB, every footprint has pads with pin numbers and net names!
# This gives us the GROUND TRUTH of what is physically connected on the board!
print("="*60)
print("GROUND TRUTH PCB PAD-TO-NET CONNECTIONS:")
print("="*60)

# Extract all footprints
fp_matches = re.finditer(r'\(footprint\s+"([^"]+)".*?\(property\s+"Reference"\s+"([^"]+)".*?\n\t\)', text, re.DOTALL)

modules_to_inspect = ['J2', 'U1', 'J12', 'SENS1', 'SENS2', 'U2', 'J3', 'J4', 'J5', 'J6', 'J10', 'J7', 'J8', 'SW1', 'Q1', 'Q2']

for m in fp_matches:
    fp_str = m.group(0)
    ref_m = re.search(r'\(property\s+"Reference"\s+"([^"]+)"', fp_str)
    ref = ref_m.group(1) if ref_m else '?'
    if ref in modules_to_inspect:
        val_m = re.search(r'\(property\s+"Value"\s+"([^"]+)"', fp_str)
        val = val_m.group(1) if val_m else '?'
        print(f"\nComponent {ref} ({val}):")
        # Find all pads
        pads = re.finditer(r'\(pad\s+"([^"]+)".*?\(net\s+"([^"]*)"\)', fp_str, re.DOTALL)
        for p in pads:
            pad_num, net = p.groups()
            print(f"  Pad {pad_num:4s} -> Net: {net}")
