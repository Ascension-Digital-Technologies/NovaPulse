#!/usr/bin/env bash
set -euo pipefail
TX=${1:-2000}
BATCH=${2:-100}
PULSE=${3:-100}
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
./scripts/build.sh >/dev/null
./scripts/keygen_4node.sh >/dev/null
rm -rf data reports
mkdir -p data reports
pids=()
cleanup(){ for p in "${pids[@]:-}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT
for i in 0 1 2 3; do
  ./build/novanode --config "config/node${i}.conf" --peer-exchange --discovered-peer-file "data/validator-${i}-discovered.peers" --checkpoint-every 5 >"reports/node${i}.wan.log" 2>&1 &
  pids+=("$!")
done
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 --listen 127.0.0.1:9100 --tx "$TX" --batch "$BATCH" --pause-us "$PULSE" --receipt-timeout-ms 5000 --report-json reports/bench_wan_identity.json --report-csv reports/bench_wan_identity.csv
sleep 1
for i in 0 1 2 3; do
  ./build/novapeers --in "data/validator-${i}-discovered.peers" --out "reports/validator-${i}-exported.peers" --advertise "127.0.0.1:$((9000+i))" >/dev/null || true
done
./scripts/collect_metrics.sh reports/wan_metrics.json >/dev/null || true
printf 'wan_identity PASS\n'
