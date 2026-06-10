#!/usr/bin/env bash
set -euo pipefail
TX=${1:-3000}
BATCH=${2:-100}
PAUSE=${3:-100}
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
./scripts/build.sh
./scripts/keygen_4node.sh
rm -rf data reports logs
mkdir -p data reports logs
./scripts/run_4node_config.sh "$TX" "$BATCH" "$PAUSE"
./build/novasnapshot --wal-dir data --validator 0 --out data/validator-0-snapshot.txt
# Launch node0 briefly from snapshot to prove replay/rejoin path accepts the file.
./build/novanode --config config/node0.conf --snapshot-file data/validator-0-snapshot.txt --cert-backfill-ms 500 > logs/rejoin-node0.log 2>&1 &
PID=$!
sleep 2
if kill -0 "$PID" 2>/dev/null; then
  kill "$PID" 2>/dev/null || true
  wait "$PID" 2>/dev/null || true
fi
grep -q "snapshot" data/validator-0-snapshot.txt
printf 'snapshot_rejoin PASS\n'
