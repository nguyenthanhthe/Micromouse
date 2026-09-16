import os
import re

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

def find_sheets():
    sch = os.path.join(ref_dir, "Micromouse.kicad_sch")
    with open(sch, "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()
    print("=== SHEETS IN TOP-LEVEL SCHEMATIC ===")
    sheets = re.findall(r'\(sheet\b.*?\n  \)', c, re.DOTALL)
    for s in sheets:
        name = re.search(r'\(property\s+\"Sheetname\"\s+\"([^\"]+)\"', s)
        sfile = re.search(r'\(property\s+\"Sheetfile\"\s+\"([^\"]+)\"', s)
        print("Sheet:", name.group(1) if name else "?", "-> File:", sfile.group(1) if sfile else "?")

def inspect_pcb():
    pcb = os.path.join(ref_dir, "Micromouse.kicad_pcb")
    with open(pcb, "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()
    
    print("\n=== PCB TEXT STRINGS (SILKSCREEN / FAB / ETC) ===")
    # Find all gr_text
    texts = re.findall(r'\(gr_text\s+\"([^\"]+)\"\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\)\s+\(layer\s+\"([^\"]+)\"', c)
    for t, x, y, rot, layer in texts:
        print(f"  Layer: {layer:15s} | Pos: ({x:7s}, {y:7s}) | Text: {repr(t)}")

    # Footprint texts (reference, value, user silkscreen inside footprints)
    fp_texts = re.findall(r'\(fp_text\s+(?:user|reference|value)\s+\"([^\"]+)\"\s+\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\)\s+\(layer\s+\"([^\"]+)\"', c)
    print("\n=== FOOTPRINT SILKSCREEN TEXTS OF NOTE ===")
    for t, x, y, rot, layer in fp_texts:
        if any(keyword in t.lower() for keyword in ["konar", "adam", "iwach", "mouse", "lipo", "batt", "sensor", "led", "sw", "stm32", "esp"]):
            print(f"  Layer: {layer:15s} | Pos: ({x:7s}, {y:7s}) | Text: {repr(t)}")

    # PCB Bounding box from edge cuts
    lines = re.findall(r'\(gr_line\s+\(start\s+([0-9.-]+)\s+([0-9.-]+)\)\s+\(end\s+([0-9.-]+)\s+([0-9.-]+)\)\s+\(stroke[^)]+\)\s+\(layer\s+\"Edge\.Cuts\"\)', c)
    arcs = re.findall(r'\(gr_arc\s+\(start\s+([0-9.-]+)\s+([0-9.-]+)\)\s+\(mid\s+([0-9.-]+)\s+([0-9.-]+)\)\s+\(end\s+([0-9.-]+)\s+([0-9.-]+)\)\s+\(stroke[^)]+\)\s+\(layer\s+\"Edge\.Cuts\"\)', c)
    xs, ys = [], []
    for x1, y1, x2, y2 in lines:
        xs.extend([float(x1), float(x2)])
        ys.extend([float(y1), float(y2)])
    for x1, y1, x2, y2, x3, y3 in arcs:
        xs.extend([float(x1), float(x2), float(x3)])
        ys.extend([float(y1), float(y2), float(y3)])
    if xs and ys:
        print(f"\n=== PCB DIMENSIONS (Edge.Cuts) ===")
        print(f"  X: min={min(xs):.2f} mm, max={max(xs):.2f} mm -> Width = {max(xs)-min(xs):.2f} mm")
        print(f"  Y: min={min(ys):.2f} mm, max={max(ys):.2f} mm -> Height = {max(ys)-min(ys):.2f} mm")

    # Key Footprint locations
    # (footprint "..." ... (at X Y [rot]) ... (fp_text reference "..." ...)
    footprints = re.findall(r'\(footprint\s+\"([^\"]+)\"\s+\(layer\s+\"([^\"]+)\"\).*?\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\).*?\(fp_text\s+reference\s+\"([^\"]+)\"', c, re.DOTALL)
    print(f"\n=== KEY FOOTPRINT PLACEMENTS ({len(footprints)} total footprints) ===")
    key_refs = ["IC501", "J201", "J302", "U202", "U301", "IC302", "U401", "J601", "J602", "D501", "D502", "D503", "D504", "D505", "D506", "Q501", "Q502", "Q503", "Q504", "Q505", "Q506", "H201", "H202", "H203", "H204", "H401", "H402", "H403", "H404"]
    for fp, layer, x, y, rot, ref in footprints:
        if ref in key_refs or ref.startswith("H") or ref.startswith("SW"):
            print(f"  {ref:8s} ({fp:40s}) layer={layer:10s} at ({float(x):7.2f}, {float(y):7.2f})")

find_sheets()
inspect_pcb()
