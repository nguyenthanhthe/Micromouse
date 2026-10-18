with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    lines = f.readlines()

print("Lines 12220 to 12250:")
for i in range(12220, min(len(lines), 12250)):
    print(f"{i+1}: {repr(lines[i])}")

print("\nSearch for net definitions:")
for i, l in enumerate(lines[:500]):
    if "(net " in l:
        print(f"{i+1}: {repr(l)}")

print("\nSearch for zones:")
for i, l in enumerate(lines):
    if "(zone" in l:
        print(f"{i+1}: {repr(l)}")
        for j in range(i, min(len(lines), i+15)):
            print(f"  {j+1}: {repr(lines[j])}")
        break
