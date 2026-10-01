#!/usr/bin/env bash
# Run +3V3 (37 MST connections) in bounded chunks so no single invocation
# exceeds the shell timeout. Each call routes up to 6 new connections and
# persists the board; the connectivity-aware router skips finished edges.
set -uo pipefail
cd /d/Project/Mircomouse
PY="/c/Program Files/KiCad/10.0/bin/python.exe"
LOG=route_3v3_progress.log
for i in 1 2 3 4 5 6 7 8; do
  echo "=== chunk $i $(date +%H:%M:%S) ===" >> "$LOG"
  "$PY" -u hardware/tools/route_board.py --nets +3V3 \
      --maxedges 6 --report route_3v3_chunk.json 2>/dev/null |
      grep -aE "OK|FAIL|Saved" >> "$LOG"
  comps=$(python - <<'EOF'
import json
try:
    d=json.load(open('route_3v3_chunk.json'))
    print(d['+3V3']['components'])
except Exception:
    print('?')
EOF
)
  echo "chunk $i components=$comps" >> "$LOG"
  if [ "$comps" = "1" ]; then
    echo "+3V3 COMPLETE at chunk $i" >> "$LOG"
    break
  fi
done
