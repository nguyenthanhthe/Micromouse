import re
import os

print("="*60)
print("1. CHECKING BATTERY SENSE VOLTAGE DIVIDER")
print("="*60)
# Look in schematics for R1, R2 or VBAT_SENSE
with open('hardware/01_Power.kicad_sch', 'r', encoding='utf-8') as f:
    power_sch = f.read()

# Find R1 and R2 values
r1_val = re.search(r'\(property "Reference" "R1"\).*?\(property "Value" "([^"]+)"', power_sch, re.DOTALL)
r2_val = re.search(r'\(property "Reference" "R2"\).*?\(property "Value" "([^"]+)"', power_sch, re.DOTALL)
print(f"R1: {r1_val.group(1) if r1_val else 'Not found'}")
print(f"R2: {r2_val.group(1) if r2_val else 'Not found'}")

print("\n" + "="*60)
print("2. CHECKING I2C PULL-UP RESISTORS")
print("="*60)
with open('hardware/04_Sensors_ToF.kicad_sch', 'r', encoding='utf-8') as f:
    sens_sch = f.read()

# Search for SCL / SDA pullups
for ref in ['R5', 'R6', 'R13', 'R14', 'R15', 'R16', 'R10', 'R11', 'R12']:
    val = re.search(rf'\(property "Reference" "{ref}"\).*?\(property "Value" "([^"]+)"', sens_sch, re.DOTALL)
    if val:
        print(f"  {ref}: {val.group(1)}")

print("\n" + "="*60)
print("3. CHECKING ALL GLOBAL LABELS ACROSS SCHEMATICS")
print("="*60)
labels_per_sheet = {}
for sf in [f for f in os.listdir('hardware') if f.endswith('.kicad_sch') and f != 'Mircomouse.kicad_sch']:
    with open(os.path.join('hardware', sf), 'r', encoding='utf-8') as f:
        t = f.read()
    gl = re.findall(r'\(global_label\s+"([^"]+)"', t)
    for l in gl:
        labels_per_sheet.setdefault(l, []).append(sf)

print("Global label frequency:")
single_sheet_labels = []
for l, sheets in sorted(labels_per_sheet.items()):
    cnt = len(sheets)
    unique_sheets = set(sheets)
    if len(unique_sheets) == 1:
        single_sheet_labels.append((l, list(unique_sheets)[0], cnt))
    print(f"  {l:20s}: appears {cnt:2d} times in sheets: {unique_sheets}")

if single_sheet_labels:
    print("\nWARNING: Labels appearing in ONLY ONE sheet (possible unconnected/dangling net!):")
    for l, s, cnt in single_sheet_labels:
        print(f"  --> {l} in {s} (count: {cnt})")
else:
    print("\nAll global labels are interconnected across multiple sheets!")
