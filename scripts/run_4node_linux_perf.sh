#!/usr/bin/env bash
set -euo pipefail
TX="${1:-2000}"
BATCH="${2:-100}"
PAUSE_US="${3:-100}"
./scripts/keygen_4node.sh
rm -rf data logs reports
mkdir -p data logs reports
pids=()
cleanup(){ for p in "${pids[@]:-}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT
for i in 0 1 2 3; do
  ./build/novanode --config "config/node${i}.conf" --linux-perf --udp-batch --udp-batch-size 32 --socket-rxbuf 8388608 --socket-txbuf 8388608 >"logs/node${i}.log" 2>&1 &
  pids+=("$!")
done
sleep 2
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 --listen 127.0.0.1:9100 --tx "$TX" --batch "$BATCH" --pause-us "$PAUSE_US" --lanes 6 --report-json reports/linux_perf_4node.json --report-csv reports/linux_perf_4node.csv
sleep 1
for i in 0 1 2 3; do grep -E "linux_perf|udp_batch|status" "logs/node${i}.log" | tail -6 || true; done
