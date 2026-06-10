#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TX="${1:-1000}"
BATCH="${2:-100}"
./scripts/run_4node_net_split.sh "$TX" "$BATCH" 9100
python3 - <<'PY'
import json, pathlib
p=pathlib.Path('reports/net_split_4node.json')
if p.exists():
    data=json.loads(p.read_text())
else:
    data={}
summary={
  'version':'4.0.0',
  'mode':'reuseport-fanout-net-split',
  'tx_sent':data.get('tx_sent',0),
  'batches_final':data.get('batches_final',0),
  'finalized_tps':data.get('finalized_tps',0),
  'report':'reports/net_split_4node.json'
}
pathlib.Path('reports/reuseport_fanout_summary.json').write_text(json.dumps(summary, indent=2)+"\n")
print(json.dumps(summary, indent=2))
PY
