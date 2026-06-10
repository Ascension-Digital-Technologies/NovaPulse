#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${ROOT}/build"
cmake -S "${ROOT}" -B "${BUILD}" -GNinja
cmake --build "${BUILD}" -j"${JOBS:-2}"
ctest --test-dir "${BUILD}" --output-on-failure -R 'invarianttest|partitiontest|byzantinematrixtest|recoveryconvergencetest|conflictcerttest'
"${BUILD}/novasim" --tx 10000 --duration-ms 10000 --seed 45
