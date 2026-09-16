import os
import re

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

def parse_symbol_pins_and_nets(sch_file, symbol_ref):
    with open(os.path.join(ref_dir, sch_file), "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()

    # Find the symbol definition or instance for symbol_ref
    # In KiCad 7, let's locate the symbol block
    # Let's search for the symbol block containing (property "Reference" "symbol_ref"
    pattern = re.compile(r'\(symbol\s+\(lib_id\s+\"[^\"]+\"\)(.*?)\n  \)', re.DOTALL)
    for m in pattern.finditer(c):
        block = m.group(0)
        if f'"{symbol_ref}"' in block:
            print(f"=== FOUND {symbol_ref} in {sch_file} ===")
            # extract properties
            props = re.findall(r'\(property\s+\"([^\"]+)\"\s+\"([^\"]+)\"', block)
            for k, v in props:
                print(f"  Property: {k} = {v}")
            # extract position
            at_m = re.search(r'\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\)', block)
            if at_m:
                print(f"  Position: {at_m.groups()}")
            # extract pins
            pins = re.findall(r'\(pin\s+\"([^\"]+)\"\s+\(uuid\s+\"([^\"]+)\"\)', block)
            print(f"  Pins ({len(pins)}): {pins[:10]}...")

def inspect_oled():
    sch = os.path.join(ref_dir, "Microcontroller.kicad_sch")
    with open(sch, "r", encoding="utf-8", errors="ignore") as f:
        c = f.read()
    # Find text "OLED" and lines around it
    idx = c.find("OLED")
    if idx != -1:
        start = max(0, idx - 500)
        end = min(len(c), idx + 2000)
        print("=== OLED SECTION IN Microcontroller.kicad_sch ===")
        print(c[start:end])

def search_buzzer():
    print("=== SEARCHING FOR BUZZER / AUDIO / BEEP ===")
    for fn in os.listdir(ref_dir):
        if fn.endswith(('.kicad_sch', '.kicad_pcb')):
            fp = os.path.join(ref_dir, fn)
            with open(fp, "r", encoding="utf-8", errors="ignore") as f:
                content = f.read()
            for term in ["buzz", "piezo", "sound", "speaker", "beep", "audio"]:
                m = re.findall(term, content, re.I)
                if m:
                    print(f"  Found '{term}' in {fn}: {len(m)} occurrences")

parse_symbol_pins_and_nets("DistanceSensors.kicad_sch", "IC501")
inspect_oled()
search_buzzer()
