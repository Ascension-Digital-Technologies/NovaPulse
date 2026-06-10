#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
./build/novasnapshot --wal-dir data --validator "${1:-0}" --out "data/validator-${1:-0}-snapshot.txt"
./build/novareplay --wal-dir data --validator "${1:-0}" --validators 4 --faults 1
