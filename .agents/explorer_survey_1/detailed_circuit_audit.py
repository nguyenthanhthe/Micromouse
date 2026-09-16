import os
import re

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

def audit_ir_circuit():
    sch = os.path.join(ref_dir, "DistanceSensors.kicad_sch")
    with open(sch, "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()

    print("==================================================")
    print("=== AUDIT: 6-CHANNEL IR SENSORS (DistanceSensors.kicad_sch) ===")
    
    # Let's inspect ULN2003 wiring
    # Find all wires and labels near IC501
    labels = re.findall(r'\(global_label\s+\"([^\"]+)\"\s+\(shape\s+([^\)]+)\)\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)', c)
    print("Global labels in DistanceSensors:")
    for l, shp, x, y in labels:
        print(f"  {l:15s} shape={shp:10s} at ({x}, {y})")

    # Let's extract wire connections or trace nets
    # In KiCad 7, wires are: (wire (pts (xy X1 Y1) (xy X2 Y2)))
    # Labels at (X Y) connect to wire at (X Y)
    # Pins at (X Y) connect to wire at (X Y)
    # Let's find all text blocks with notes
    texts = re.findall(r'\(text\s+\"([^\"]+)\"\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)', c)
    print("\nText notes:")
    for t, x, y in texts:
        print(f"  at ({x}, {y}): {repr(t)}")

def audit_mcu():
    sch = os.path.join(ref_dir, "Microcontroller.kicad_sch")
    with open(sch, "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()

    print("\n==================================================")
    print("=== AUDIT: MCU & ESP32 & HMI (Microcontroller.kicad_sch) ===")
    
    # Global labels
    labels = re.findall(r'\(global_label\s+\"([^\"]+)\"\s+\(shape\s+([^\)]+)\)\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)', c)
    print(f"Global labels ({len(labels)}):")
    for l, shp, x, y in sorted(labels):
        print(f"  {l:20s} shape={shp:10s} at ({x}, {y})")

    # Local labels
    loc_labels = re.findall(r'\(label\s+\"([^\"]+)\"\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)', c)
    print(f"\nLocal labels ({len(loc_labels)}):")
    for l, x, y in sorted(loc_labels):
        print(f"  {l:20s} at ({x}, {y})")

    # Text notes
    texts = re.findall(r'\(text\s+\"([^\"]+)\"\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)', c)
    print(f"\nText notes ({len(texts)}):")
    for t, x, y in texts:
        print(f"  at ({x}, {y}): {repr(t)}")

audit_ir_circuit()
audit_mcu()
