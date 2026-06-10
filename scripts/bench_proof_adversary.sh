#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
mkdir -p logs reports data keys
./build/novakeygen --validators 4 --out keys >/dev/null
rm -f data/*.wal
pids=()
trap 'for p in "${pids[@]:-}"; do kill "$p" >/dev/null 2>&1 || true; done' EXIT
COMMON="--validators 4 --faults 1 --lanes 6 --layout performance --verify-tiles 2 --lock-tiles 2 --execute-tiles 2 --pulse-ms 40 --receipt-target 127.0.0.1:9100 --wal-dir data --require-signatures --genesis-file keys/genesis.txt --proof-backend compact"
./build/novanode --id 0 --key-file keys/validator-0.key --bind 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 $COMMON --corrupt-proof-every 5 > logs/proof_adv_node0.log 2>&1 & pids+=("$!")
./build/novanode --id 1 --key-file keys/validator-1.key --bind 127.0.0.1:9001 --peer 127.0.0.1:9000 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 $COMMON > logs/proof_adv_node1.log 2>&1 & pids+=("$!")
./build/novanode --id 2 --key-file keys/validator-2.key --bind 127.0.0.1:9002 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9003 $COMMON > logs/proof_adv_node2.log 2>&1 & pids+=("$!")
./build/novanode --id 3 --key-file keys/validator-3.key --bind 127.0.0.1:9003 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 $COMMON > logs/proof_adv_node3.log 2>&1 & pids+=("$!")
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --listen 127.0.0.1:9100 --tx "${1:-10000}" --batch "${2:-100}" --pause-us "${3:-100}" --lanes 6 --receipt-timeout-ms 7000 \
  --report-json reports/bench_proof_adversary.json --report-csv reports/bench_proof_adversary.csv
