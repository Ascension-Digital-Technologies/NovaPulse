#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TX="${1:-1000}"
BATCH="${2:-100}"
./scripts/run_4node_txbatch.sh "$TX" "$BATCH" 9100
python3 - <<'PY'
import json, pathlib
p=pathlib.Path('reports/txbatch_4node.json')
data=json.loads(p.read_text()) if p.exists() else {}
metrics=pathlib.Path('reports/txbatch_metrics.txt').read_text(errors='ignore') if pathlib.Path('reports/txbatch_metrics.txt').exists() else ''
summary={
  'version':'4.0.0',
  'mode':'tx-source-batch-iouring-boundary',
  'tx_sent':data.get('tx_sent',0),
  'batches_final':data.get('batches_final',0),
  'finalized_tps':data.get('finalized_tps',0),
  'report':'reports/txbatch_4node.json',
  'metrics_file':'reports/txbatch_metrics.txt',
  'metrics_contains_txbatch':'tx_source_batch' in metrics,
  'metrics_contains_iouring':'iouring_experiment' in metrics or 'iouring_exp' in metrics,
}
pathlib.Path('reports/txbatch_iouring_summary.json').write_text(json.dumps(summary, indent=2)+"\n")
print(json.dumps(summary, indent=2))
PY
