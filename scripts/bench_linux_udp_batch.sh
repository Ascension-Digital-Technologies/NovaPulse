#!/usr/bin/env bash
set -euo pipefail
PACKETS="${1:-50000}"
PAYLOAD="${2:-256}"
mkdir -p reports
./build/novanetbench --packets "$PACKETS" --payload "$PAYLOAD" --port 9400 | tee reports/netbench_sendto.txt
./build/novanetbench --packets "$PACKETS" --payload "$PAYLOAD" --port 9401 --batch --batch-size 32 | tee reports/netbench_sendmmsg.txt
