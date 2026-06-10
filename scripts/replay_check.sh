#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novareplay ]; then
  ./scripts/build.sh
else
  cmake --build build --parallel >/dev/null
fi
./build/novareplay --wal-dir "${1:-data}" --validator "${2:-0}" --validators 4 --faults 1
