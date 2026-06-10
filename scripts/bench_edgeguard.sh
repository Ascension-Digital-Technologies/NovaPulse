#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
./scripts/run_4node_edgeguard.sh "${1:-2000}" "${2:-100}" "${3:-9100}"
python3 - <<'PY'
import json, pathlib
p=pathlib.Path('reports/bench_edgeguard.json')
data=json.loads(p.read_text()) if p.exists() else {}
out={
  'version':'4.0.0',
  'mode':'edgeguard',
  'tx_sent':data.get('tx_sent',0),
  'batches_final':data.get('batches_final',0),
  'finality_p50_ms':data.get('finality_p50_ms',0),
  'status':data.get('status','UNKNOWN'),
}
pathlib.Path('reports/edgeguard_summary.json').write_text(json.dumps(out, indent=2)+'\n')
print('edgeguard_summary', json.dumps(out, sort_keys=True))
PY
