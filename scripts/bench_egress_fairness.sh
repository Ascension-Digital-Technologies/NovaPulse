#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TX="${1:-2000}"
BATCH="${2:-100}"
./scripts/run_4node_egress.sh "$TX" "$BATCH" 9100
python3 - <<'PY'
import json, pathlib
out = {'version':'4.0.0','mode':'egress_fairness','reports':{}}
for path in pathlib.Path('reports').glob('*.json'):
    try: out['reports'][path.name]=json.loads(path.read_text())
    except Exception: pass
pathlib.Path('reports/egress_fairness_summary.json').write_text(json.dumps(out, indent=2))
print('egress_fairness_summary reports/egress_fairness_summary.json')
PY
