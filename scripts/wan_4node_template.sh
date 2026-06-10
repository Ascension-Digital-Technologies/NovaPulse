#!/usr/bin/env bash
set -euo pipefail
# Template for remote hosts. Run one validator per server after copying keys/genesis/config.
# Usage: ./scripts/wan_4node_template.sh config/node0.conf
cd "$(dirname "$0")/.."
CONFIG="${1:-config/server-template.conf}"
mkdir -p logs data
if [ ! -x build/novanode ]; then ./scripts/build.sh; fi
exec ./build/novanode --config "$CONFIG" --linux-perf
