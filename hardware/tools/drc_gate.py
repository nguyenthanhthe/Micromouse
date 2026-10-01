#!/usr/bin/env python3
"""DRC gate for the Mircomouse board (PLAN.md section 6.1).

Runs kicad-cli pcb drc with --severity-all --refill-zones, parses the JSON,
prints a summary, and exits non-zero when the gate fails.

Gate pass = 0 violations of any severity AND 0 unconnected items.

Usage: python.exe tools/drc_gate.py [board] [--out drc_gate.json] [--quiet]
"""
import json
import subprocess
import sys
from collections import Counter
from pathlib import Path

KICAD_CLI = r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"


def run(board="hardware/Mircomouse.kicad_pcb", out="drc_gate.json"):
    cmd = [
        KICAD_CLI, "pcb", "drc",
        "--severity-all",
        "--refill-zones",
        "--format", "json",
        "--units", "mm",
        "--output", out,
        board,
    ]
    p = subprocess.run(cmd, capture_output=True, text=True)
    if not Path(out).exists():
        print("DRC FAILED TO RUN")
        print(p.stdout[-3000:])
        print(p.stderr[-3000:])
        sys.exit(2)
    return json.loads(Path(out).read_text())


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    board = args[0] if args else "hardware/Mircomouse.kicad_pcb"
    out = "drc_gate.json"
    if "--out" in sys.argv:
        out = sys.argv[sys.argv.index("--out") + 1]

    data = run(board, out)

    viol = data.get("violations", [])
    unconn = data.get("unconnected_items", [])
    parity = data.get("schematic_parity", [])

    by_sev = Counter(v.get("severity", "?") for v in viol)
    by_type = Counter(v.get("type", "?") for v in viol)

    print(f"=== DRC GATE: {board} ===")
    print(f"violations       : {len(viol)}  {dict(by_sev)}")
    print(f"unconnected      : {len(unconn)}")
    print(f"schematic_parity : {len(parity)}")

    if by_type:
        print("\nBy type:")
        for t, n in by_type.most_common():
            print(f"  {n:4}  {t}")

    if viol:
        print("\nViolations:")
        for v in viol:
            items = ", ".join(
                f"{i.get('description','?')}" for i in v.get("items", [])
            )
            pos = ""
            if v.get("items"):
                it = v["items"][0]
                pos = f" @({it.get('pos',{}).get('x','?')},{it.get('pos',{}).get('y','?')})"
            print(f"  [{v.get('severity')}] {v.get('type')}{pos}: {items}")

    if unconn:
        print("\nUnconnected items:")
        for u in unconn:
            items = ", ".join(
                f"{i.get('description','?')}" for i in u.get("items", [])
            )
            print(f"  {items}")

    ok = not viol and not unconn
    print(f"\nGATE: {'PASS' if ok else 'FAIL'}")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
