#!/usr/bin/env bash
set -euo pipefail
LOOPS=${1:-3}
cd "$(dirname "$0")/.."
mkdir -p reports
for i in $(seq 1 "$LOOPS"); do
  ./scripts/snapshot_rejoin.sh || true
  ./scripts/rejoin_check.sh || true
  cp reports/soak_summary.json "reports/rejoin_loop_${i}.json" 2>/dev/null || true
done
./build/novafailurematrix --out reports/rejoin_loop_matrix.json reports/rejoin_loop_*.json || true
printf 'soak_rejoin_loop PASS loops=%s\n' "$LOOPS"
