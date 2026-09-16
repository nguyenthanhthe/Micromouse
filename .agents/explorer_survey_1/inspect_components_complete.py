import os
import re

sch_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

def parse_kicad_sch(filepath):
    with open(filepath, "r", encoding="utf-8", errors="ignore") as f:
        content = f.read()
    
    # We want to find symbols and their properties
    # In KiCad 6/7, symbol format:
    # (symbol (lib_id "...") (at ...) (unit ...) ...
    #   (property "Reference" "..." ...)
    #   (property "Value" "..." ...)
    #   (property "Footprint" "..." ...)
    #   (pin "..." (uuid ...))
    #   (instances (project "Micromouse" (path "..." (reference "...") (unit ...))))
    # )
    
    symbols = []
    # Split by "(symbol "
    # But note nested symbols in lib_symbols vs sheet symbols. Sheet symbols have (lib_id ...) and (instances ...)
    # lib_symbols are defined under (lib_symbols ...)
    # Sheet instances are defined after lib_symbols
    
    # Let's find all (symbol (lib_id ...) blocks that have (instances ...)
    # Regex to match symbol blocks
    pattern = re.compile(r'\(symbol\s+\(lib_id\s+\"([^\"]+)\"\)(.*?)\n  \)', re.DOTALL)
    for m in pattern.finditer(content):
        block = m.group(2)
        lib_id = m.group(1)
        
        # Check if it has instances
        ref_prop = re.search(r'\(property\s+\"Reference\"\s+\"([^\"]+)\"', block)
        val_prop = re.search(r'\(property\s+\"Value\"\s+\"([^\"]+)\"', block)
        fp_prop = re.search(r'\(property\s+\"Footprint\"\s+\"([^\"]*)\"', block)
        at_prop = re.search(r'\(at\s+([0-9.-]+)\s+([0-9.-]+)(?:\s+([0-9.-]+))?\)', block)
        
        # Instance reference
        inst_ref = re.findall(r'\(project\s+\"Micromouse\"\s+\(path\s+\"[^\"]+\"\s+\(reference\s+\"([^\"]+)\"\)', block)
        
        reference = inst_ref[0] if inst_ref else (ref_prop.group(1) if ref_prop else "?")
        value = val_prop.group(1) if val_prop else "?"
        footprint = fp_prop.group(1) if fp_prop else ""
        at_pos = at_prop.groups() if at_prop else ()
        
        # Pins in this symbol instance
        pins = re.findall(r'\(pin\s+\"([^\"]+)\"\s+\(uuid\s+\"([^\"]+)\"\)', block)
        
        symbols.append({
            'ref': reference,
            'val': value,
            'lib_id': lib_id,
            'footprint': footprint,
            'at': at_pos,
            'pins': pins,
            'block': block
        })
    return symbols, content

for fname in ["Micromouse.kicad_sch", "DistanceSensors.kicad_sch", "Power.kicad_sch", "Microcontroller.kicad_sch", "Motors.kicad_sch", "imu.kicad_sch"]:
    fpath = os.path.join(sch_dir, fname)
    syms, _ = parse_kicad_sch(fpath)
    real_syms = [s for s in syms if not s['ref'].startswith("#")]
    print(f"=== {fname}: {len(real_syms)} components ===")
    real_syms.sort(key=lambda x: x['ref'])
    for s in real_syms:
        print(f"  {s['ref']:8s}: {s['val']:25s} | Footprint: {s['footprint']}")
