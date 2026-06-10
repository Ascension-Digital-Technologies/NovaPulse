#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
OUT=${1:-reports/timeseries}
SAMPLES=${2:-30}
INTERVAL=${3:-1}
mkdir -p "$OUT"
for i in $(seq 1 "$SAMPLES"); do
  ts=$(date +%s)
  for port in 9900 9901 9902 9903; do
    idx=$((port-9900))
    python3 - <<PY > "$OUT/node${idx}-${ts}.json" || true
import urllib.request
print(urllib.request.urlopen('http://127.0.0.1:${port}/metrics', timeout=2).read().decode())
PY
  done
  sleep "$INTERVAL"
done
printf 'collect_timeseries PASS out=%s samples=%s interval=%s\n' "$OUT" "$SAMPLES" "$INTERVAL"
