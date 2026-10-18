import re, math

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Let's inspect J2 motor driver pins:
# Left column of J2 at X=105.6025:
# Pin 3 (MOT_L_P): Y = 94.52
# Pin 5 (MOT_L_N): Y = 97.06
# Pin 7 (MOT_R_P): Y = 99.60
# Pin 9 (MOT_R_N): Y = 102.14

# Encoders:
# J7 (Left):
# Pin 1 (MOT_L_P): (120.65, 110.10)
# Pin 6 (MOT_L_N): (110.65, 110.10)
# J8 (Right):
# Pin 1 (MOT_R_P): (120.14, 81.71)
# Pin 6 (MOT_R_N): (110.14, 81.71)

print("=== Analyzing Motor Routes ===")
print("MOT_L_P: from (105.60, 94.52) to (120.65, 110.10)")
print("MOT_L_N: from (105.60, 97.06) to (110.65, 110.10)")
print("MOT_R_P: from (105.60, 99.60) to (120.14, 81.71)")
print("MOT_R_N: from (105.60, 102.14) to (110.14, 81.71)")

# Check what segments currently exist for these 4 nets
for net in ['MOT_L_P', 'MOT_L_N', 'MOT_R_P', 'MOT_R_N']:
    print(f"\nCurrent {net}:")
    for m in re.finditer(r'\(segment\s+\(start\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(end\s+([-0-9\.]+)\s+([-0-9\.]+)\)\s+\(width\s+([-0-9\.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"' + re.escape(net) + r'"\)', text):
        print(f"  ({m.group(1)}, {m.group(2)}) -> ({m.group(3)}, {m.group(4)}) w={m.group(5)} lay={m.group(6)}")
