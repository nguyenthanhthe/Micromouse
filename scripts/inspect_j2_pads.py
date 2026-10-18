with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

idx = text.find('"Reference" "J2"')
start = text.rfind('(footprint', 0, idx)
# find closing footprint
depth = 0
end = start
for i in range(start, len(text)):
    if text[i] == '(': depth += 1
    elif text[i] == ')':
        depth -= 1
        if depth == 0:
            end = i + 1
            break

fp_text = text[start:end]
import re
print("=== J2 Footprint Pads ===")
for m in re.finditer(r'\(pad\s+"([^"]+)".*?\(at\s+([-\d.]+)\s+([-\d.]+)[^\)]*\).*?\(net\s+"([^"]*)"\)', fp_text, re.DOTALL):
    print(f"Pad {m.group(1):2s} at ({float(m.group(2)):6.2f}, {float(m.group(3)):6.2f}) -> {m.group(4)}")

