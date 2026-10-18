# Proper segment replacement
with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# KiCad s-expression segments are:
# \t(segment\n\t\t(start ...)\n\t\t(end ...)\n\t\t(width ...)\n\t\t(layer ...)\n\t\t(net ...)\n\t\t(uuid ...)\n\t)

import re

# Find all segment blocks
pattern = re.compile(r'(\t\(segment\n\t\t\(start [^\n]+\n\t\t\(end [^\n]+\n\t\t\(width [^\n]+\n\t\t\(layer [^\n]+\n\t\t\(net "Net-\(J11-\+\)"\)\n\t\t\(uuid [^\n]+\n\t\)\n)')

matches = pattern.findall(text)
print(f"Matched {len(matches)} exact J11 segments!")

cleaned_text = pattern.sub('', text)
print(f"Original len: {len(text)}, Cleaned len: {len(cleaned_text)}, diff: {len(text) - len(cleaned_text)}")
