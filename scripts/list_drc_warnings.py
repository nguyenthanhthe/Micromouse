with open('Mircomouse-drc.rpt', 'r', encoding='utf-8') as f:
    text = f.read()

lines = text.splitlines()
i = 0
while i < len(lines):
    line = lines[i]
    if line.startswith('[') and not line.startswith('[lib_footprint_issues]'):
        print(line)
        if i + 1 < len(lines): print(" ", lines[i+1])
        if i + 2 < len(lines): print(" ", lines[i+2])
        if i + 3 < len(lines) and lines[i+3].strip().startswith('@'): print(" ", lines[i+3])
        print('-'*40)
    i += 1



