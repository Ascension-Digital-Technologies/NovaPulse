#!/usr/bin/env bash
set -euo pipefail
TX=${1:-1000}
BATCH=${2:-100}
RECEIPT=${3:-9100}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
./scripts/keygen_4node.sh >/dev/null
rm -rf data reports logs
mkdir -p data reports logs
PIDS=()
cleanup(){ for p in "${PIDS[@]:-}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT
for i in 0 1 2 3; do
  port=$((9000+i))
  metrics=$((9900+i))
  receipt_target="127.0.0.1:${RECEIPT}"
  ./build/novanode --config "config/node${i}.conf" \
    --receipt-target "$receipt_target" \
    --metrics-bind "127.0.0.1:${metrics}" \
    --linux-perf --udp-batch --net-rx-tiles 2 --net-tx-tiles 2 \
    --peer-egress-queues --transport-qos --qos-max-tokens 2048 --qos-congestion-high 2048 \
    >"logs/node${i}.log" 2>&1 &
  PIDS+=("$!")
  sleep 0.15
  echo "started node $i on $port"
done
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --tx "$TX" --batch "$BATCH" --listen "127.0.0.1:${RECEIPT}" \
  --report-json reports/bench_qos.json --report-csv reports/bench_qos.csv
