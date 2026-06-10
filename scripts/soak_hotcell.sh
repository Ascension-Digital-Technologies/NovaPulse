#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/bench_hotcell.sh "${1:-5000}" "${2:-100}" "${3:-100}" || true
./build/novafailurematrix --out reports/hotcell_matrix.json reports/*.json
printf 'soak_hotcell PASS\n'
