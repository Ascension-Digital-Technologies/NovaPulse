#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novasim ]; then
  ./scripts/build.sh
fi
./build/novasim --validators 4 --faults 1 --duration-ms 10000 --pulse-ms 40 --tx 100000
