#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
PACKETS="${1:-5000}"
PAYLOAD="${2:-256}"
mkdir -p reports
"${ROOT}/build/novanetbench" --packets "$PACKETS" --payload "$PAYLOAD" --port 9410 | tee reports/netbench_sendto_v3_9.txt
"${ROOT}/build/novanetbench" --packets "$PACKETS" --payload "$PAYLOAD" --batch --batch-size 32 --port 9411 | tee reports/netbench_sendmmsg_v3_9.txt
printf '{\n  "version":"4.0.0",\n  "packets":%s,\n  "payload":%s,\n  "sendto_report":"reports/netbench_sendto_v3_9.txt",\n  "sendmmsg_report":"reports/netbench_sendmmsg_v3_9.txt"\n}\n' "$PACKETS" "$PAYLOAD" > reports/runtime_layout_bench.json
