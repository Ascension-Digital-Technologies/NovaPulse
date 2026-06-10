#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
CONFIG="${1:-config/node0.conf}"
LOG_DIR="${LOG_DIR:-logs}"
mkdir -p "$LOG_DIR"
if [ ! -x build/novanode ]; then ./scripts/build.sh; fi
while true; do
  stamp=$(date -u +%Y%m%dT%H%M%SZ)
  echo "[$stamp] starting novanode --config $CONFIG"
  ./build/novanode --config "$CONFIG" 2>&1 | tee -a "$LOG_DIR/forever-$(basename "$CONFIG").log"
  echo "[$(date -u +%Y%m%dT%H%M%SZ)] node exited; restarting in 2 seconds"
  sleep 2
done
