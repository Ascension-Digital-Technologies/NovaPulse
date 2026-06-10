#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --build build --parallel >/dev/null 2>&1 || ./scripts/build.sh
mkdir -p logs data reports
pids=()
cleanup() { for pid in "${pids[@]:-}"; do kill "$pid" 2>/dev/null || true; done; }
trap cleanup EXIT
COMMON="--validators 4 --faults 1 --lanes 6 --layout performance --verify-tiles 2 --lock-tiles 2 --execute-tiles 2 --pulse-ms 40 --receipt-target 127.0.0.1:9100 --wal-dir data"
for i in 0 1 2 3; do
  port=$((9000+i)); peers=""; for j in 0 1 2 3; do [ "$i" = "$j" ] || peers="$peers --peer 127.0.0.1:$((9000+j))"; done
  ./build/novanode --id "$i" --bind "127.0.0.1:$port" $peers $COMMON > "logs/hotcell_node$i.log" 2>&1 & pids+=("$!")
done
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --listen 127.0.0.1:9100 --tx "${1:-20000}" --batch "${2:-100}" --pause-us "${3:-100}" --lanes 6 --hot-cell --fixed-pulse --yellow-every 11 --receipt-timeout-ms 5000 \
  --report-json reports/bench_hotcell.json --report-csv reports/bench_hotcell.csv
