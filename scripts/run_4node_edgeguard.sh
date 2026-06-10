#!/usr/bin/env bash
set -euo pipefail
TX=${1:-1000}
BATCH=${2:-100}
RECEIPT=${3:-9100}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
if [ ! -x build/novanode ]; then ./scripts/build.sh >/dev/null; else cmake --build build --parallel >/dev/null; fi
./scripts/keygen_4node.sh >/dev/null
rm -rf data reports logs
mkdir -p data reports logs
PIDS=()
cleanup(){ for p in "${PIDS[@]:-}"; do kill "$p" 2>/dev/null || true; done; wait 2>/dev/null || true; }
trap cleanup EXIT
for i in 0 1 2 3; do
  metrics=$((9900+i))
  ./build/novanode --config "config/node${i}.conf" \
    --receipt-target "127.0.0.1:${RECEIPT}" \
    --metrics-bind "127.0.0.1:${metrics}" \
    --linux-perf --udp-batch --net-rx-tiles 2 --net-tx-tiles 2 \
    --ingress-protection --ingress-queue-high 2048 --ingress-malformed-burst 16 \
    --peer-egress-queues --transport-qos --edge-guard \
    --edge-wal-file "data/validator-${i}-edge.wal" \
    >"logs/node${i}.log" 2>&1 &
  PIDS+=("$!")
  sleep 0.15
  echo "started edge-guard node $i"
done
sleep 1
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 \
  --tx "$TX" --batch "$BATCH" --listen "127.0.0.1:${RECEIPT}" \
  --report-json reports/bench_edgeguard.json --report-csv reports/bench_edgeguard.csv
python3 - <<'PY'
import json, urllib.request
for port in (9900, 9901, 9902, 9903):
    try:
        with urllib.request.urlopen(f'http://127.0.0.1:{port}/metrics', timeout=1) as r:
            data=json.loads(r.read().decode())
            print(f"metrics:{port} node={data['node']} finalized={data['tx_finalized']} edge_events={data.get('edge_events')} edge_penalties={data.get('edge_penalties')} edge_quarantined={data.get('edge_quarantined')} status={data['status']}")
    except Exception as e:
        print(f"metrics:{port} unavailable: {e}")
PY
