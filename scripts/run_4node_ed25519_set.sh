#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -x build/novanode ]; then ./scripts/build.sh; else cmake --build build --parallel >/dev/null; fi
mkdir -p logs data keys reports
rm -f data/validator-*.wal data/validator-*-*.wal reports/v4_6_ed25519_set.* || true
pids=()
cleanup(){ for pid in "${pids[@]:-}"; do kill "$pid" 2>/dev/null || true; done; }
trap cleanup EXIT
./build/novakeygen --out keys --validators 4 --faults 1 --network 1 >/dev/null
for id in 0 1 2 3; do
  ./build/novanode --config "config/node$id.conf" --proof-backend ed25519-set > "logs/node$id-ed25519-set.log" 2>&1 & pids+=("$!")
done
sleep 1
./build/novaflood \
  --target 127.0.0.1:9000 \
  --target 127.0.0.1:9001 \
  --target 127.0.0.1:9002 \
  --target 127.0.0.1:9003 \
  --listen 127.0.0.1:9100 \
  --tx "${1:-1000}" --batch "${2:-100}" --pause-us "${3:-100}" --lanes 6 \
  --receipt-timeout-ms 5000 \
  --report-json reports/v4_6_ed25519_set.json \
  --report-csv reports/v4_6_ed25519_set.csv
python3 - <<'PY'
import json, urllib.request
for port in (9900, 9901, 9902, 9903):
    try:
        with urllib.request.urlopen(f'http://127.0.0.1:{port}/metrics', timeout=1) as r:
            data=json.loads(r.read().decode())
            print(f"metrics:{port} node={data['node']} finalized={data['tx_finalized']} invalid_certs={data.get('invalid_certificates', 0)} status={data['status']}")
    except Exception as e:
        print(f"metrics:{port} unavailable: {e}")
PY
sleep 1
echo "--- node0 ed25519-set tail ---"
tail -80 logs/node0-ed25519-set.log || true
