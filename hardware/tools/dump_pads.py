#!/usr/bin/env python3
"""Dump every pad on the board with absolute position, size, shape, layers, net.

Usage: python.exe dump_pads.py [board.kicad_pcb] [out.json]
"""
import json
import sys

import pcbnew


def mm(v):
    return round(pcbnew.ToMM(v), 4)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "hardware/Mircomouse.kicad_pcb"
    out = sys.argv[2] if len(sys.argv) > 2 else "hardware/tools/pads.json"
    board = pcbnew.LoadBoard(path)

    data = {}
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        fpos = fp.GetPosition()
        frot = fp.GetOrientationDegrees()
        entry = {
            "value": fp.GetValue(),
            "footprint": str(fp.GetFPID().GetLibItemName()),
            "layer": fp.GetLayerName(),
            "pos": [mm(fpos.x), mm(fpos.y)],
            "rot": round(frot, 2),
            "pads": {},
        }
        for p in fp.Pads():
            pos = p.GetPosition()
            sz = p.GetSize()
            layers = [board.GetLayerName(l) for l in p.GetLayerSet().Seq()]
            entry["pads"][p.GetNumber() or "_"] = {
                "pos": [mm(pos.x), mm(pos.y)],
                "size": [mm(sz.x), mm(sz.y)],
                "shape": p.GetShape(),
                "attrib": "SMD" if p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD else "PTH",
                "drill": mm(p.GetDrillSize().x) if p.GetDrillSize().x else 0,
                "net": p.GetNetname(),
                "layers": layers,
                "rot": round(p.GetOrientationDegrees(), 2),
            }
        data[ref] = entry

    with open(out, "w") as f:
        json.dump(data, f, indent=1)
    print(f"Wrote {out}: {len(data)} footprints, "
          f"{sum(len(v['pads']) for v in data.values())} pads")


if __name__ == "__main__":
    main()
