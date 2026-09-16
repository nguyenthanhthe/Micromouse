import os
import re
from collections import defaultdict

ipc_path = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference\production\Micromouse_2024-03-28_10-48-47\netlist.ipc"
sch_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

with open(ipc_path, "r", encoding="utf-8", errors="ignore") as f:
    lines = f.readlines()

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
            pin = pin_str[1:] if pin_str.startswith("-") else pin_str
            if not ref.startswith("VIA"):
                nets[net_name].append((ref, pin))
                comp_pins[ref][pin] = net_name

out = []

out.append("# COMPREHENSIVE COMPONENT PIN & NET MAPPING\n")

def get_comp_info(ref):
    lines = []
    lines.append(f"### Component: {ref}")
    if ref not in comp_pins:
        lines.append("  *NOT FOUND IN NETLIST*\n")
        return "\n".join(lines)
    for p in sorted(comp_pins[ref].keys(), key=lambda x: (0, int(x)) if x.isdigit() else (1, str(x))):
        n = comp_pins[ref][p]
        others = [f"{r}.{pn}" for r, pn in nets[n] if not (r == ref and pn == p)]
        lines.append(f"- Pin {p:4s} -> Net: `{n:20s}` | Connected to: {', '.join(others)}")
    lines.append("")
    return "\n".join(lines)

# 1. IC501 (ULN2003)
out.append("## 1. IC501 (ULN2003ADR - IR Pulse Driver)\n")
out.append(get_comp_info("IC501"))

# 2. 6-Channel IR Optical Array
out.append("## 2. 6-Channel IR Optical Array\n")
out.append("### Emitters (D501 - D506) and Driver Resistors (R502, R504, R506, R508, R510, R512)")
for d in ["D501", "D502", "D503", "D504", "D505", "D506", "D507", "D508", "D509"]:
    out.append(get_comp_info(d))
for r in ["R502", "R504", "R506", "R508", "R510", "R512"]:
    out.append(get_comp_info(r))

out.append("### Receivers (Q501 - Q506) and Pull-Down/Pull-Up Resistors & Caps")
for q in ["Q501", "Q502", "Q503", "Q504", "Q505", "Q506"]:
    out.append(get_comp_info(q))
for r in ["R501", "R503", "R505", "R507", "R509", "R511"]:
    out.append(get_comp_info(r))
for c in ["C501", "C502", "C503", "C504", "C505", "C506"]:
    out.append(get_comp_info(c))

# 3. IMU Headers (J601 BNO055, J602 MPU6050)
out.append("## 3. IMU Interface (J601, J602)\n")
out.append(get_comp_info("J601"))
out.append(get_comp_info("J602"))

# 4. Microcontroller U301 (STM32F405RGT6)
out.append("## 4. Microcontroller U301 (STM32F405RGT6)\n")
out.append(get_comp_info("U301"))

# 5. Modules targeted for elimination: ESP32-S3 (IC302), OLED (J302), BNO055 (J601)
out.append("## 5. Modules Targeted for Elimination\n")
out.append("### ESP32-S3 (IC302)")
out.append(get_comp_info("IC302"))
out.append("### OLED Header (J302)")
out.append(get_comp_info("J302"))

# 6. HMI Components (LEDs, Buttons, Buzzer)
out.append("## 6. HMI Components\n")
for led in ["D302", "D303", "D305", "D306", "D307", "D204", "D205"]:
    out.append(get_comp_info(led))
for sw in ["SW301", "SW302", "SW303", "SW304", "SW305", "SW306", "SW201"]:
    out.append(get_comp_info(sw))

# 7. Power Supply & Battery Monitor
out.append("## 7. Power & Battery Sensing\n")
for ref in ["J201", "SW201", "Q201", "U202", "R205", "R206", "C206", "J202", "U201"]:
    out.append(get_comp_info(ref))

# 8. Motor Driver (U401 TB6612FNG, J401, J402)
out.append("## 8. Motor Driver TB6612FNG (U401)\n")
out.append(get_comp_info("U401"))
out.append(get_comp_info("J401"))
out.append(get_comp_info("J402"))

with open(r"D:\Project\Micromouse\.agents\explorer_survey_1\netlist_dump.md", "w", encoding="utf-8") as f:
    f.write("\n".join(out))

print("Dump complete: netlist_dump.md written successfully.")
