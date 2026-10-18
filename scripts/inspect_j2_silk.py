with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

import re

# Find all fp_text or gr_text near J2 coordinates (X ~ 105.6, Y ~ 92)
print("=== Silkscreen near J2 (105.6, 92) ===")
for m in re.finditer(r'\(gr_text\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)\s+\(layer\s+"F\.SilkS"\)', text, re.DOTALL):
    val = m.group(1)
    x = float(m.group(2))
    y = float(m.group(3))
    if 95 <= x <= 125 and 80 <= y <= 110:
        print(f"  gr_text '{val}' at ({x:.2f}, {y:.2f})")

idx = text.find('"Reference" "J2"')
start = text.rfind('(footprint', 0, idx)
end = text.find('\n\t)', idx)
fp_text = text[start:end+1500]
for m in re.finditer(r'\(fp_text\s+\w+\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\)\s+\(layer\s+"F\.SilkS"\)', fp_text, re.DOTALL):
    print(f"  fp_text '{m.group(1)}' at ({m.group(2)}, {m.group(3)})")
