#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p reports
for port in 9900 9901 9902 9903; do
  idx=$((port-9900))
  if command -v curl >/dev/null 2>&1; then
    curl -fsS "http://127.0.0.1:${port}/metrics" > "reports/node${idx}_metrics.json" || true
  elif command -v python3 >/dev/null 2>&1; then
    python3 - <<PY > "reports/node${idx}_metrics.json" || true
import urllib.request
print(urllib.request.urlopen('http://127.0.0.1:${port}/metrics', timeout=2).read().decode())
PY
  fi
done
./build/novasoakreport --out reports/soak_summary.json reports/node*_metrics.json
