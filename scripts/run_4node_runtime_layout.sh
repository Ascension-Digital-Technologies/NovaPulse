#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TX="${1:-1000}"
BATCH="${2:-100}"
RECEIPT_PORT="${3:-9100}"
./scripts/keygen_4node.sh >/dev/null
rm -rf data logs reports
mkdir -p data logs reports
pids=()
cleanup(){ for p in "${pids[@]:-}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT
for i in 0 1 2 3; do
  port=$((9000+i)); metrics=$((9900+i));
  ./build/novanode \
    --config "config/node${i}.conf" \
    --key-file "keys/validator-${i}.key" --genesis-file keys/genesis.txt --require-signatures \
    --linux-perf --udp-batch --udp-batch-size 32 \
    --net-rx-tiles 1 --net-tx-tiles 1 --reuseport-fanout 1 \
    --rx-packet-budget 256 --tx-packet-budget 256 --numa-aware --kernel-bypass \
    --metrics-bind "127.0.0.1:${metrics}" --metrics-http --receipt-target "127.0.0.1:${RECEIPT_PORT}" \
    > "logs/runtime-node${i}.log" 2>&1 &
  pids+=("$!")
done
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --tx "$TX" --batch "$BATCH" --listen "127.0.0.1:${RECEIPT_PORT}" \
  --report-json reports/runtime_layout_4node.json --report-csv reports/runtime_layout_4node.csv
sleep 1
./scripts/collect_metrics.sh > reports/runtime_layout_metrics.txt || true
grep -h "runtime_plan\|net_layout\|kernel_bypass\|udp_batch\|status" logs/runtime-node0.log | tail -20 || true
