import re

ref_pcb = r'd:\Project\uet micromouse\Micromouse\hardware\Micromouse.kicad_pcb'
with open(ref_pcb, 'r', encoding='utf-8') as f:
    text = f.read()

print("File size:", len(text))

# Check netclasses
netclasses = re.findall(r'\(netclass\s+"([^"]+)"[\s\S]*?\)', text)
print(f"Netclasses in reference: {len(netclasses)}")

# Check segment widths
widths = {}
for m in re.finditer(r'\(segment[^\)]*\(width\s+([-0-9\.]+)\)[^\)]*\(net\s+"([^"]+)"\)', text):
    w = float(m.group(1))
    net = m.group(2)
    if net not in widths:
        widths[net] = set()
    widths[net].add(w)

print("\n--- Track widths per net in reference board (sample) ---")
for net in sorted(widths.keys()):
    if any(k in net.upper() for k in ['BAT', '5V', '3V3', 'MOT', 'GND', 'PWR']):
        print(f"  {net}: {sorted(list(widths[net]))}")

# Check connectors J (encoders, motors)
print("\n--- Connectors in reference board ---")
for m in re.finditer(r'\(footprint\s+"([^"]+)"[\s\S]*?\(property\s+"Reference"\s+"(J\d+)"\)[\s\S]*?\(property\s+"Value"\s+"([^"]+)"\)', text):
    print(f"  {m.group(2)}: {m.group(3)} ({m.group(1)})")
