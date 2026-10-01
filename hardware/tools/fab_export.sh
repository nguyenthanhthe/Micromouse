#!/usr/bin/env bash
# Phase 6 manufacturing package per PLAN.md sec.6.3-6.4 — run from repo root.
# Prerequisite: board DRC gate passed, zones filled, aux origin set to the
# board's lower-left corner.
set -euo pipefail
KCL="/c/Program Files/KiCad/10.0/bin/kicad-cli.exe"
BOARD=hardware/Mircomouse.kicad_pcb
SCH=hardware/Mircomouse.kicad_sch
OUT=gerber
mkdir -p "$OUT"

"$KCL" pcb export gerbers \
  --layers "F.Cu,B.Cu,F.Mask,B.Mask,F.Paste,B.Paste,F.SilkS,B.SilkS,Edge.Cuts" \
  --exclude-dnp-footprints \
  --no-netlist \
  --output "$OUT/" "$BOARD"

"$KCL" pcb export drill \
  --excellon --generate-map --map-format pdf \
  --separate-th \
  --drill-origin absolute \
  --output "$OUT/" "$BOARD"

"$KCL" pcb export pos \
  --format csv --units mm --side both \
  --exclude-fp-th \
  --output "$OUT/Mircomouse-positions.csv" "$BOARD"

"$KCL" pcb export ipcd356 \
  --output "$OUT/Mircomouse-test.ipc" "$BOARD"

"$KCL" sch export bom \
  --format CSV --field-separator "," \
  --output "$OUT/Mircomouse-BOM.csv" "$SCH" 2>/dev/null || \
"$KCL" sch export bom --output "$OUT/Mircomouse-BOM.csv" "$SCH"

"$KCL" pcb export step \
  --output "$OUT/Mircomouse.step" "$BOARD"

ls -la "$OUT"
