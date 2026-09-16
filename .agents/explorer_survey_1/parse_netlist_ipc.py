import os
import re
from collections import defaultdict

ipc_path = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\production\Micromouse_2024-03-28_10-48-47\netlist.ipc"

with open(ipc_path, "r", encoding="utf-8", errors="ignore") as f:
    lines = f.readlines()

# Format of IPC-D-356 netlist:
# 317NET_NAME         REF -PIN ...
# 327NET_NAME         REF -PIN ...
nets = defaultdict(list)
comp_pins = defaultdict(dict)

for line in lines:
    if line.startswith("317") or line.startswith("327"):
        net_name = line[3:20].strip()
        rest = line[20:].strip()
        parts = rest.split()
        if len(parts) >= 2:
            ref = parts[0]
            pin_str = parts[1]
            if pin_str.startswith("-"):
                pin = pin_str[1:]
            else:
                pin = pin_str
            nets[net_name].append((ref, pin))
            comp_pins[ref][pin] = net_name

print(f"Total unique nets: {len(nets)}")
print(f"Total components in netlist: {len(comp_pins)}")

def show_comp(ref):
    print(f"\n==============================")
    print(f"COMPONENT {ref}:")
    if ref not in comp_pins:
        print("  NOT FOUND IN NETLIST!")
        return
    for pin in sorted(comp_pins[ref].keys(), key=lambda x: int(x) if x.isdigit() else x):
        net = comp_pins[ref][pin]
        # Find what else is on this net
        other = [f"{r}.{p}" for r, p in nets[net] if not (r == ref and p == pin)]
        print(f"  Pin {pin:4s} -> Net: {net:20s} (connected to: {', '.join(other[:5])}{'...' if len(other) > 5 else ''})")

for r in ["IC501", "U301", "IC302", "U401", "U202", "J201", "J202", "J601", "J602", "J302"]:
    show_comp(r)

# Search for any buzzer, beep, audio in nets or comps
print("\n=== SEARCHING NETS FOR BUZZ / BEEP / AUDIO / OLED ===")
for net in sorted(nets.keys()):
    if any(k in net.lower() for k in ["buzz", "beep", "sound", "audio", "oled", "imu", "lipo", "batt"]):
        print(f"  Net: {net:25s} -> {nets[net]}")
