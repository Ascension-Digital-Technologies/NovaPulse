#!/usr/bin/env bash
set -euo pipefail
VALIDATOR=${1:-0}
LANES=${2:-6}
./build/novastate --wal-dir data --validator "$VALIDATOR" --lanes "$LANES" --out "data/validator-${VALIDATOR}-state-manifest.txt"
