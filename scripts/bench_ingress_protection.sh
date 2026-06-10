#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
./scripts/run_4node_ingress.sh "${1:-2000}" "${2:-100}" "${3:-9100}"
python3 - <<'PY'
import json, pathlib
p=pathlib.Path('reports/bench_ingress.json')
if p.exists():
    d=json.loads(p.read_text())
    print('ingress_bench PASS', 'tx_sent=', d.get('tx_sent'), 'batches_final=', d.get('batches_final'))
else:
    raise SystemExit('missing reports/bench_ingress.json')
PY
