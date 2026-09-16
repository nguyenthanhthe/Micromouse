import os
import sys
import re

sys.stdout.reconfigure(encoding='utf-8')

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"
ipc_path = os.path.join(ref_dir, "production", "Micromouse_2024-03-28_10-48-47", "netlist.ipc")

# Parse netlist.ipc
comp_pins = {}
nets = {}
with open(ipc_path, "r", encoding="utf-8", errors="ignore") as f:
    for line in f:
        if line.startswith("317") or line.startswith("327"):
            net_name = line[3:20].strip()
            rest = line[20:].strip().split()
            if len(rest) >= 2:
                ref = rest[0]
                pin = rest[1][1:] if rest[1].startswith("-") else rest[1]
                if not ref.startswith("VIA"):
                    comp_pins.setdefault(ref, {})[pin] = net_name
                    nets.setdefault(net_name, []).append((ref, pin))

print("==================================================")
print("=== 1. IR EMITTER DRIVER (IC501) & SENSORS ===")
print("==================================================")
print(f"IC501 pin count: {len(comp_pins.get('IC501', {}))}")
for p in sorted(comp_pins.get('IC501', {}).keys(), key=lambda x: int(x) if x.isdigit() else x):
    net = comp_pins['IC501'][p]
    others = [f"{r}.{pn}" for r, pn in nets.get(net, []) if r != 'IC501']
    print(f"  Pin {p:2s} -> {net:20s} (connected to: {', '.join(others)})")

print("\n--- IR EMITTER DIODES D501 - D506 & RESISTORS ---")
for i in range(1, 7):
    d_ref = f"D50{i}"
    r_ref = f"R50{i}"
    print(f"{d_ref}:")
    for p in sorted(comp_pins.get(d_ref, {}).keys(), key=lambda x: int(x) if x.isdigit() else x):
        print(f"  Pin {p}: {comp_pins[d_ref][p]}")
    print(f"{r_ref}:")
    for p in sorted(comp_pins.get(r_ref, {}).keys(), key=lambda x: int(x) if x.isdigit() else x):
        print(f"  Pin {p}: {comp_pins[r_ref][p]}")

print("\n--- IR RECEIVERS Q501 - Q506 & RESISTORS & CAPS ---")
for i in range(1, 7):
    q_ref = f"Q50{i}"
    # Let's find associated resistors and caps
    print(f"{q_ref}:")
    for p in sorted(comp_pins.get(q_ref, {}).keys(), key=lambda x: int(x) if x.isdigit() else x):
        net = comp_pins[q_ref][p]
        others = [f"{r}.{pn}" for r, pn in nets.get(net, []) if r != q_ref]
        print(f"  Pin {p} -> {net:15s} (connected to: {', '.join(others)})")

print("\n==================================================")
print("=== 2. BATTERY & POWER ROUTING ===")
print("==================================================")
for ref in ["J201", "SW201", "Q201", "U202", "R205", "R206", "C206"]:
    print(f"{ref}:")
    for p in sorted(comp_pins.get(ref, {}).keys(), key=lambda x: int(x) if x.isdigit() else x):
        net = comp_pins.get(ref, {}).get(p, "")
        others = [f"{r}.{pn}" for r, pn in nets.get(net, []) if r != ref]
        print(f"  Pin {p} -> {net:15s} (connected to: {', '.join(others)})")

