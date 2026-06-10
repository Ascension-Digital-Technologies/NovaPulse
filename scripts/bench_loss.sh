#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/fault_4node.sh "${1:-10000}" "${2:-100}" "${3:-100}"
