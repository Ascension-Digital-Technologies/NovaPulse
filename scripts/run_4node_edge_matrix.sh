#!/usr/bin/env bash
set -euo pipefail
TX=${1:-1000}
BATCH=${2:-100}
RECEIPT_PORT=${3:-9100}
rm -rf data reports logs
mkdir -p data reports logs
./build/novakeygen --validators 4 --out keys >/dev/null
for i in 0 1 2 3; do
  ./build/novanode --config "config/node${i}.conf" \
    --edge-guard --edge-peer-state --edge-aware-routing --ingress-protection --transport-qos --peer-egress-queues \
    --edge-wal-file "data/validator-${i}-edge.wal" --edge-report-file "reports/validator-${i}-edge-live.json" \
    >"logs/node${i}.log" 2>&1 &
  echo $! >"logs/node${i}.pid"
done
cleanup(){ for f in logs/node*.pid; do [ -f "$f" ] && kill "$(cat "$f")" 2>/dev/null || true; done; }
trap cleanup EXIT
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --listen "127.0.0.1:${RECEIPT_PORT}" --tx "$TX" --batch "$BATCH" --report-json reports/edge_matrix_flood.json --report-csv reports/edge_matrix_flood.csv
sleep 1
for i in 0 1 2 3; do
  ./build/novaedge --wal "data/validator-${i}-edge.wal" --out "reports/validator-${i}-edge-report.json" || true
done
