#!/usr/bin/env bash
set -euo pipefail
URL="${1:-http://127.0.0.1:9900/metrics}"
python3 - <<PY
import json, urllib.request
url = "$URL"
with urllib.request.urlopen(url, timeout=2) as r:
    data=json.loads(r.read().decode())
print(json.dumps(data, indent=2, sort_keys=True))
PY
