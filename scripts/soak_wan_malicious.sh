#!/usr/bin/env bash
set -euo pipefail
DURATION=${1:-60}
TX=${2:-2000}
BATCH=${3:-100}
./scripts/run_4node_edge_matrix.sh "$TX" "$BATCH" 9100 &
pid=$!
sleep "$DURATION" || true
wait "$pid" || true
./scripts/bench_edge_matrix.sh 500 100
