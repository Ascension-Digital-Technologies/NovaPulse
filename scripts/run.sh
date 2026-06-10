#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novanode ]; then
  ./scripts/build.sh
fi
./build/novanode
