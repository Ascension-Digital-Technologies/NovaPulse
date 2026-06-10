#!/usr/bin/env bash
set -euo pipefail
VALIDATOR=${1:-0}
FROM=${2:-1}
TO=${3:-100}
./build/novacatchup --wal-dir data --validator "$VALIDATOR" --from-batch "$FROM" --to-batch "$TO" --out "data/validator-${VALIDATOR}-catchup-plan.txt"
