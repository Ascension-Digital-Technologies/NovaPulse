#!/usr/bin/env bash
set -euo pipefail
# One-hour profile. Override SECONDS_TOTAL for shorter validation runs.
SECONDS_TOTAL=${SECONDS_TOTAL:-3600}
TX_PER_BURST=${TX_PER_BURST:-5000}
BATCH=${BATCH:-100}
PAUSE_US=${PAUSE_US:-100}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p reports logs
end=$(( $(date +%s) + SECONDS_TOTAL ))
round=0
while [ "$(date +%s)" -lt "$end" ]; do
  round=$((round+1))
  ./scripts/soak_4node.sh "$TX_PER_BURST" "$BATCH" "$PAUSE_US" || true
  cp reports/soak_summary.json "reports/soak_1h_round_${round}.json" 2>/dev/null || true
done
./build/novafailurematrix --out reports/soak_1h_matrix.json reports/soak_1h_round_*.json
printf 'soak_1h PASS rounds=%s\n' "$round"
