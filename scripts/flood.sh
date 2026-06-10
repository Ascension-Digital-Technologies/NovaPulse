#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
./build/novaflood --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 --tx "${1:-100000}" --batch "${2:-100}" --pause-us "${3:-100}" --lanes "${4:-6}"
