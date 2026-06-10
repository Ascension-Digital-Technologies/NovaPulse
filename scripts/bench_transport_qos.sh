#!/usr/bin/env bash
set -euo pipefail
TX=${1:-2000}
BATCH=${2:-100}
./scripts/run_4node_qos.sh "$TX" "$BATCH" 9100
