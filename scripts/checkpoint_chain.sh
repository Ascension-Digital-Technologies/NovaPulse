#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novacheckpoint ]; then ./scripts/build.sh; else cmake --build build --parallel >/dev/null; fi
mkdir -p reports
for id in 0 1 2 3; do
  if [ -f "data/validator-$id-state-deltas.wal" ]; then
    ./build/novacheckpoint --wal-dir data --validator "$id" --validators 4 --faults 1 --lanes 6 --interval "${1:-5}" --out "reports/validator-$id-checkpoints.txt"
  fi
done
python3 - <<'PY'
from pathlib import Path
roots={}
for path in sorted(Path('reports').glob('validator-*-checkpoints.txt')):
    vals=[]
    for line in path.read_text().splitlines():
        if line.startswith('CheckpointCertificate,'):
            p=line.split(',')
            vals.append((p[1],p[8],p[9]))
    roots[path.name]=vals
print('checkpoint_files', len(roots))
for name, vals in roots.items():
    print(name, 'checkpoints', len(vals), 'last', vals[-1] if vals else 'none')
if roots and not all(vals for vals in roots.values()):
    raise SystemExit(1)
last=[vals[-1] for vals in roots.values() if vals]
if last and any(item != last[0] for item in last):
    raise SystemExit('checkpoint root mismatch')
if last:
    print('checkpoint_converged', last[0])
PY
