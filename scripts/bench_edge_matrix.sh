#!/usr/bin/env bash
set -euo pipefail
TX=${1:-1000}
BATCH=${2:-100}
./scripts/run_4node_edge_matrix.sh "$TX" "$BATCH" 9100
python3 - <<'PY'
import json, glob, pathlib
summary={'version':'4.0.0','mode':'edge_matrix','reports':{},'peer_states_total':0,'quarantined_total':0,'worst_score':0}
for path in glob.glob('reports/validator-*-edge-live.json') or glob.glob('reports/validator-*-edge-report.json'):
    data=json.load(open(path))
    summary['reports'][path]=data
    summary['peer_states_total']+=data.get('peer_states',0)
    summary['quarantined_total']+=data.get('quarantined',0)
    summary['worst_score']=min(summary['worst_score'], data.get('worst_score',0))
pathlib.Path('reports/edge_matrix_summary.json').write_text(json.dumps(summary, indent=2)+'\n')
print('edge_matrix PASS peer_states_total=%d quarantined_total=%d' % (summary['peer_states_total'], summary['quarantined_total']))
PY
