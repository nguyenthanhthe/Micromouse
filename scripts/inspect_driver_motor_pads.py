import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's inspect J2 (motor driver) pads
print("=== J2 Pads ===")
idx = text.find('"J2"')
if idx != -1:
    fp = text[text.rfind('(footprint', 0, idx):text.find('\n\t)', idx)]
    for m in re.finditer(r'\(pad\s+"([^"]+)"[^\)]*\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        print(f"  Pad {m.group(1):2s} at ({m.group(2)}, {m.group(3)}) net={m.group(4)}")

# Let's inspect J7 pads
print("\n=== J7 Pads ===")
idx = text.find('"J7"')
if idx != -1:
    fp = text[text.rfind('(footprint', 0, idx):text.find('\n\t)', idx)]
    for m in re.finditer(r'\(pad\s+"([^"]+)"[^\)]*\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        print(f"  Pad {m.group(1):2s} at ({m.group(2)}, {m.group(3)}) net={m.group(4)}")

# Let's inspect J8 pads
print("\n=== J8 Pads ===")
idx = text.find('"J8"')
if idx != -1:
    fp = text[text.rfind('(footprint', 0, idx):text.find('\n\t)', idx)]
    for m in re.finditer(r'\(pad\s+"([^"]+)"[^\)]*\(at\s+([-0-9\.]+)\s+([-0-9\.]+)[^\)]*\)[\s\S]*?\(net\s+"([^"]*)"\)', fp):
        print(f"  Pad {m.group(1):2s} at ({m.group(2)}, {m.group(3)}) net={m.group(4)}")
