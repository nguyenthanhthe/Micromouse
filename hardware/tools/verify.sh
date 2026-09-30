#!/usr/bin/env bash
# Full acceptance gate for Phase 1 (placement) and Phase 5 (silkscreen).
#
# Mirrors the review criteria in docs/PCB_ROUTING_PLAN.md sections 1.5 and 5.6.
# Run from the repository root:
#
#     bash hardware/tools/verify.sh
#
# Exit status is non-zero if any gate fails.

set -u

KICAD_BIN="${KICAD_BIN:-/c/Program Files/KiCad/10.0/bin}"
PY="${KICAD_BIN}/python.exe"
CLI="${KICAD_BIN}/kicad-cli.exe"
PCB="hardware/Mircomouse.kicad_pcb"
TMP="${TMPDIR:-/tmp}/mircomouse-verify"
mkdir -p "${TMP}"

fail=0

step() { printf '\n=== %s ===\n' "$1"; }
bad()  { printf '  FAIL: %s\n' "$1"; fail=1; }

step "Phase 1 + Phase 5 gate: kicad-cli pcb drc --severity-all"
"${CLI}" pcb drc --severity-all --format json -o "${TMP}/drc.json" "${PCB}" >/dev/null 2>&1
python - "${TMP}/drc.json" <<'PY'
import collections, json, sys
d = json.load(open(sys.argv[1]))
v = d.get("violations", [])
print("  violations: %d" % len(v))
for t, n in collections.Counter(x["type"] for x in v).most_common():
    print("     %-28s %d" % (t, n))
# Section 1.5 and 5.6 pass thresholds.
want = ("shorting_items", "clearance", "courtyards_overlap", "invalid_outline",
        "silk_over_copper", "silk_overlap", "silk_edge_clearance",
        "copper_edge_clearance", "solder_mask_bridge")
seen = collections.Counter(x["type"] for x in v)
bad = [t for t in want if seen.get(t)]
if bad:
    print("  FAIL: %s" % ", ".join(bad))
    sys.exit(1)
print("  pass: all placement and silkscreen DRC categories are 0")
PY
[ $? -ne 0 ] && fail=1

step "Section 5.4 marking table audit"
"${PY}" hardware/tools/audit_silk.py 2>/dev/null | tail -4
[ "${PIPESTATUS[0]}" -ne 0 ] && fail=1

step "Label attribution (no drifted or duplicated legends)"
"${PY}" hardware/tools/check_labels.py 2>/dev/null | tail -6
[ "${PIPESTATUS[0]}" -ne 0 ] && fail=1

step "Silkscreen clearance (>= 0.15 mm between any two silk items)"
"${PY}" hardware/tools/check_silk_all.py 2>/dev/null | tail -3
[ "${PIPESTATUS[0]}" -ne 0 ] && fail=1

step "Pad clearance (>= 0.20 mm between pads of different nets)"
"${PY}" hardware/tools/check_clearance.py 2>/dev/null | tail -3
[ "${PIPESTATUS[0]}" -ne 0 ] && fail=1

printf '\n=== RESULT ===\n'
if [ "${fail}" -eq 0 ]; then
    echo "  ALL GATES PASS"
else
    echo "  ONE OR MORE GATES FAILED"
fi
exit "${fail}"
