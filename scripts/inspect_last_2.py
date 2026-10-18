import re

with open('hardware/Mircomouse.kicad_pcb') as f:
    text = f.read()

print("--- Segment 1: +BATT near (102.9, 110.0) ---")
for m in re.finditer(r'\(segment\s+\(start\s+102\.9\s+110\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)', text):
    print("Start (102.9, 110):", m.group(0))
for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+102\.9\s+110\)\s+\(width\s+([-0-9\.]+)\)', text):
    print("End (102.9, 110):", m.group(0))

print("\n--- Segment 2: +3V3 near (152.5, 84.1) ---")
for m in re.finditer(r'\(segment\s+\(start\s+152\.5\s+84\.1\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)', text):
    print("Start (152.5, 84.1):", m.group(0))
for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+152\.5\s+84\.1\)\s+\(width\s+([-0-9\.]+)\)', text):
    print("End (152.5, 84.1):", m.group(0))
