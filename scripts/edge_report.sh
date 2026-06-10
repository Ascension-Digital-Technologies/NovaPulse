#!/usr/bin/env bash
set -euo pipefail
WAL=${1:-data/validator-0-edge.wal}
OUT=${2:-reports/edge_abuse_report.json}
./build/novaedge --wal "$WAL" --out "$OUT"
