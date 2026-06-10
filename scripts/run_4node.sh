#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novanode ]; then
  ./scripts/build.sh
else
  cmake --build build --parallel
fi
mkdir -p logs data keys
pids=()
cleanup() {
  for pid in "${pids[@]:-}"; do
    kill "$pid" 2>/dev/null || true
  done
}
trap cleanup EXIT

./build/novakeygen --out keys --validators 4 --faults 1 --network 1 >/dev/null
COMMON="--validators 4 --faults 1 --lanes 6 --layout performance --verify-tiles 2 --lock-tiles 2 --execute-tiles 2 --pulse-ms 40 --receipt-target 127.0.0.1:9100 --wal-dir data --require-signatures --genesis-file keys/genesis.txt"
./build/novanode --id 0 --key-file keys/validator-0.key --bind 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 $COMMON > logs/node0.log 2>&1 & pids+=("$!")
./build/novanode --id 1 --key-file keys/validator-1.key --bind 127.0.0.1:9001 --peer 127.0.0.1:9000 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 $COMMON > logs/node1.log 2>&1 & pids+=("$!")
./build/novanode --id 2 --key-file keys/validator-2.key --bind 127.0.0.1:9002 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9003 $COMMON > logs/node2.log 2>&1 & pids+=("$!")
./build/novanode --id 3 --key-file keys/validator-3.key --bind 127.0.0.1:9003 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 $COMMON > logs/node3.log 2>&1 & pids+=("$!")

sleep 1
./build/novaflood \
  --target 127.0.0.1:9000 \
  --target 127.0.0.1:9001 \
  --target 127.0.0.1:9002 \
  --target 127.0.0.1:9003 \
  --listen 127.0.0.1:9100 \
  --tx "${1:-100000}" --batch "${2:-100}" --pause-us "${3:-100}" --lanes 6 --receipt-timeout-ms 5000
sleep 3

echo "--- node0 tail ---"
tail -100 logs/node0.log || true
