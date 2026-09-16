import os
import re

sch_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
ipc_path = os.path.join(sch_dir, "production", "Micromouse_2024-03-28_10-48-47", "netlist.ipc")

with open(ipc_path, "r", encoding="utf-8", errors="ignore") as f:
    lines = f.readlines()

comp_pins = {}
nets = {}
for line in lines:
    if line.startswith("317") or line.startswith("327"):
        net_name = line[3:20].strip()
        rest = line[20:].strip().split()
        if len(rest) >= 2:
            ref = rest[0]
            pin = rest[1][1:] if rest[1].startswith("-") else rest[1]
            if not ref.startswith("VIA"):
                comp_pins.setdefault(ref, {})[pin] = net_name
                nets.setdefault(net_name, []).append((ref, pin))

def print_clean(ref):
    print(f"=== {ref} ===")
    if ref not in comp_pins:
        print(" Not found")
        return
    for p in sorted(comp_pins[ref].keys(), key=lambda x: (0, int(x)) if x.isdigit() else (1, str(x))):
        n = comp_pins[ref][p]
        others = [f"{r}.{pn}" for r, pn in nets[n] if r != ref and r not in ["VIA"]]
        # filter out power rails from list of others to keep output readable
        if n in ["GND", "+3.3V", "+BATT"]:
            print(f"  Pin {p:4s} -> {n}")
        else:
            print(f"  Pin {p:4s} -> {n:20s} (connects to: {', '.join(others)})")

print("\n--- HMI LEDS & BUTTONS ---")
for r in ["D302", "D303", "D305", "D306", "D307", "D204", "D205"]:
    print_clean(r)
for r in ["SW301", "SW302", "SW303", "SW304", "SW305", "SW306", "SW201"]:
    print_clean(r)

print("\n--- POWER & BATTERY SENSING ---")
for r in ["J201", "SW201", "Q201", "U202", "R205", "R206", "C206"]:
    print_clean(r)

print("\n--- OLED CONNECTOR J302 ---")
print_clean("J302")
