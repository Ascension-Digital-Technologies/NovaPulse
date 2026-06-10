#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novakeygen ]; then
  ./scripts/build.sh
else
  cmake --build build --parallel >/dev/null
fi
mkdir -p keys
./build/novakeygen --out keys --validators 4 --faults 1 --network 1
