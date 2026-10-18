import re

with open('hardware/03_Motor_Drive.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

# Find J7 and J8
for ref in ['J7', 'J8']:
    idx = 0
    while True:
        pos = text.find(f'"{ref}"', idx)
        if pos == -1:
            break
        # find enclosing symbol
        start = text.rfind('(symbol', 0, pos)
        # find matching paren
        depth = 0
        end = start
        for i in range(start, len(text)):
            if text[i] == '(':
                depth += 1
            elif text[i] == ')':
                depth -= 1
                if depth == 0:
                    end = i + 1
                    break
        print(f"=== Schematic {ref} ===")
        print(text[start:end])
        idx = pos + 1
