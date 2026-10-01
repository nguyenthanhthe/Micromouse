#!/usr/bin/env python3
"""Phase 0 — retune net classes and board-level design rules per PLAN.md section 2.

Edits hardware/Mircomouse.kicad_pro:
  * net_settings.classes  -> target widths / clearances / via geometry
  * net_settings.netclass_patterns -> full net-to-class mapping
  * board.design_settings.rules.min_clearance 0.0 -> 0.25 (so DRC can report shorts)

Idempotent. Run:  python.exe tools/phase0_netclasses.py [--dry-run]
"""
import json
import sys
from pathlib import Path

PRO = Path("hardware/Mircomouse.kicad_pro")
DRY = "--dry-run" in sys.argv

# ---------------------------------------------------------------- class table
# name: (track_width, clearance, via_diameter, via_drill, priority)
CLASSES = {
    "Default":           (0.25, 0.25, 0.6, 0.3, 2147483647),  # Signal_LowSpeed catch-all
    "Power_HighCurrent": (1.00, 0.30, 0.8, 0.4, 1),
    "Power_Regulated":   (0.50, 0.25, 0.6, 0.3, 2),
    "Signal_Critical":   (0.25, 0.25, 0.6, 0.3, 3),
    "GND":               (0.25, 0.30, 0.6, 0.3, 4),
}

# net pattern -> class   (order matters: first match wins in KiCad by priority)
PATTERNS = [
    ("Power_HighCurrent", "+BATT"),
    ("Power_HighCurrent", "MOT_L_*"),
    ("Power_HighCurrent", "MOT_R_*"),
    ("Power_HighCurrent", "Net-(J11-+)"),
    ("Power_HighCurrent", "Net-(D1-A)"),
    ("Power_Regulated", "+3V3"),
    ("Power_Regulated", "+5V0"),
    ("Signal_Critical", "I2C1_*"),
    ("Signal_Critical", "MOT_IN*"),
    ("Signal_Critical", "MOT_EEP"),
    ("Signal_Critical", "Net-(J2-EEP)"),
    ("Signal_Critical", "MOT_FAULT"),
    ("Signal_Critical", "VBAT_SENSE"),
    ("Signal_Critical", "MPU_INT"),
    ("GND", "GND"),
]

# board-level rules
RULES = {
    "min_clearance": 0.25,          # was 0.0 -> DRC could not report shorts
    "min_track_width": 0.20,
    "min_through_hole_diameter": 0.30,
    "min_via_diameter": 0.50,
    "min_copper_edge_clearance": 0.5,
}


def main():
    pro = json.loads(PRO.read_text())

    # ---- classes -----------------------------------------------------------
    existing = {c["name"]: c for c in pro["net_settings"]["classes"]}
    new_classes = []
    for name, (w, clr, vd, vdr, prio) in CLASSES.items():
        c = existing.get(name, {})
        c.update({
            "name": name,
            "track_width": w,
            "clearance": clr,
            "via_diameter": vd,
            "via_drill": vdr,
            "priority": prio,
        })
        # keep required boilerplate keys present
        c.setdefault("bus_width", 12)
        c.setdefault("diff_pair_gap", 0.25)
        c.setdefault("diff_pair_via_gap", 0.25)
        c.setdefault("diff_pair_width", 0.2)
        c.setdefault("line_style", 0)
        c.setdefault("microvia_diameter", 0.3)
        c.setdefault("microvia_drill", 0.1)
        c.setdefault("pcb_color", "rgba(0, 0, 0, 0.000)")
        c.setdefault("schematic_color", "rgba(0, 0, 0, 0.000)")
        c.setdefault("tuning_profile", "")
        c.setdefault("wire_width", 6)
        new_classes.append(c)

    # Drop the superseded Signal_I2C class (replaced by Signal_Critical)
    pro["net_settings"]["classes"] = new_classes

    # ---- patterns ----------------------------------------------------------
    pro["net_settings"]["netclass_patterns"] = [
        {"netclass": cls, "pattern": pat} for cls, pat in PATTERNS
    ]

    # ---- board rules -------------------------------------------------------
    rules = pro["board"]["design_settings"]["rules"]
    for k, v in RULES.items():
        rules[k] = v

    # ---- report ------------------------------------------------------------
    print("Classes:")
    for c in new_classes:
        print(f"  {c['name']:<20} w={c['track_width']:.2f} "
              f"clr={c['clearance']:.2f} via={c['via_diameter']:.2f}/{c['via_drill']:.2f}")
    print(f"\nPatterns: {len(PATTERNS)}")
    print(f"Rules: min_clearance={rules['min_clearance']} "
          f"min_track={rules['min_track_width']} "
          f"min_drill={rules['min_through_hole_diameter']}")

    if DRY:
        print("\n[dry-run] nothing written")
        return
    PRO.write_text(json.dumps(pro, indent=2) + "\n")
    print(f"\nWrote {PRO}")


if __name__ == "__main__":
    main()
