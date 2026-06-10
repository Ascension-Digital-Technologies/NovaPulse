#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/fault_4node.sh 5000 100 100 | tee reports/bench_repair_gossip.txt
