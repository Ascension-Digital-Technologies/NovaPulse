#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/bench_4node.sh "${1:-100000}" "${2:-100}" "${3:-100}"
