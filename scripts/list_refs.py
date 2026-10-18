import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's list all references
refs = re.findall(r'\(property\s+"Reference"\s+"([^"]+)"', text)
print(f"Total footprints: {len(refs)}")
print("References:", sorted(set(refs)))
