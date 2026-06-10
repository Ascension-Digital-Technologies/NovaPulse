#!/usr/bin/env bash
set -euo pipefail
TX=${1:-20000}
BATCH=${2:-100}
PAUSE=${3:-100}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
if [ ! -x build/novanode ]; then ./scripts/build.sh; else cmake --build build --parallel >/dev/null; fi
mkdir -p logs data keys reports
pids=()
cleanup(){ for pid in "${pids[@]:-}"; do kill "$pid" 2>/dev/null || true; done; }
trap cleanup EXIT
./build/novakeygen --out keys --validators 4 --faults 1 --network 1 >/dev/null
for id in 0 1 2 3; do
  ./build/novanode --config "config/node$id.conf" --cert-backfill-ms 1000 > "logs/soak-node$id.log" 2>&1 & pids+=("$!")
done
sleep 1
./build/novaflood \
  --target 127.0.0.1:9000 \
  --target 127.0.0.1:9001 \
  --target 127.0.0.1:9002 \
  --target 127.0.0.1:9003 \
  --listen 127.0.0.1:9100 \
  --tx "$TX" --batch "$BATCH" --pause-us "$PAUSE" --lanes 6 \
  --receipt-timeout-ms 5000 \
  --report-json reports/v3_0_soak_4node.json \
  --report-csv reports/v3_0_soak_4node.csv
sleep 1
for port in 9900 9901 9902 9903; do
  idx=$((port-9900))
  python3 - <<PY > "reports/node${idx}_metrics.json" || true
import urllib.request
print(urllib.request.urlopen('http://127.0.0.1:${port}/metrics', timeout=2).read().decode())
PY
done
./build/novasoakreport --out reports/soak_summary.json reports/node*_metrics.json
for id in 0 1 2 3; do ./build/novasnapshot --wal-dir data --validator "$id" --out "data/validator-$id-snapshot.txt" >/dev/null || true; done
printf 'soak_4node PASS\n'
