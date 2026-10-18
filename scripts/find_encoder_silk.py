import re

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Search for gr_text with M2-, GND, ENC, 3.3V, M1+
for m in re.finditer(r'\(gr_text\s+"([^"]+)"\s+\(at\s+([-0-9\.]+)\s+([-0-9\.]+)(?:\s+([-0-9\.]+))?\)', text):
    content, x, y = m.group(1), float(m.group(2)), float(m.group(3))
    if any(k in content for k in ['M1', 'M2', 'ENC', '3.3V']):
        print(f"Silk text '{content}' at ({x}, {y})")
