#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
./scripts/build.sh >/dev/null
mkdir -p reports
for i in 0 1 2 3; do
  in="data/validator-${i}-discovered.peers"
  out="reports/validator-${i}-exported.peers"
  if [[ -f "$in" ]]; then
    ./build/novapeers --in "$in" --out "$out" --advertise "127.0.0.1:$((9000+i))"
  else
    echo "missing $in"
  fi
done
