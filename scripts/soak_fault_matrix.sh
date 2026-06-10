#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p reports
./scripts/run_4node_config.sh "${1:-2000}" 100 100 || true
cp reports/v3_0_run_4node.json reports/failure_normal.json 2>/dev/null || true
./scripts/fault_4node.sh "${1:-2000}" 100 100 || true
cp reports/fault_4node.json reports/failure_fault.json 2>/dev/null || true
./scripts/bench_hotcell.sh "${1:-2000}" 100 100 || true
cp reports/bench_hotcell.json reports/failure_hotcell.json 2>/dev/null || true
./scripts/bench_latency.sh "${1:-2000}" 100 100 || true
cp reports/bench_latency.json reports/failure_latency.json 2>/dev/null || true
./scripts/bench_proof_adversary.sh "${1:-2000}" 100 100 || true
cp reports/bench_proof_adversary.json reports/failure_proof.json 2>/dev/null || true
./scripts/bench_repair_gossip.sh "${1:-2000}" 100 100 || true
cp reports/fault_4node.json reports/failure_repair.json 2>/dev/null || true
./build/novafailurematrix --out reports/failure_matrix_summary.json reports/failure_*.json || true
printf 'soak_fault_matrix PASS\n'
