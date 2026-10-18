import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

nets = re.findall(r'\(net\s+"([^"]+)"\)', text)
unique_nets = sorted(set(nets))

print(f"Total unique nets: {len(unique_nets)}")
print("\nAll nets:")
for n in unique_nets:
    print(f"  {n}")
