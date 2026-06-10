#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [ -f keys/validator-0.key ] || ls keys/validator-*.key >/dev/null 2>&1; then
  echo "error: generated private validator keys are present under keys/. Remove them before GitHub release." >&2
  exit 1
fi

cmake -S . -B build -GNinja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"${JOBS:-2}"
ctest --test-dir build --output-on-failure
./scripts/correctness_gate.sh
./build/novasim --tx 10000 --duration-ms 10000 --seed 45 >/tmp/novapulse_sim_release_check.txt
cat /tmp/novapulse_sim_release_check.txt
if ! grep -q "status              PASS" /tmp/novapulse_sim_release_check.txt; then
  echo "error: simulator did not report PASS" >&2
  exit 1
fi

echo "github_release_check PASS"
