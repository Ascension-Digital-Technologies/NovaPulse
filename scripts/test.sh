#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --build build --parallel
ctest --test-dir build --output-on-failure
