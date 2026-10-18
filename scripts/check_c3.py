import re, math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

idx = text.find('"C3"')
start = text.rfind('(footprint', 0, idx)
end = text.find('\n\t)', idx)
print(text[start:end])
