#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
TXS="${1:-1000}"
BATCH="${2:-100}"
PULSE="${3:-100}"
./scripts/run_4node_config.sh "$TXS" "$BATCH" "$PULSE"
for id in 0 1 2 3; do
  echo "--- checkpoint gossip node$id ---"
  grep -a "checkpoints" "logs/node$id.log" | tail -1 || true
done
