#!/usr/bin/env bash
set -euo pipefail
./scripts/build.sh
./scripts/test.sh
./scripts/run_4node_config.sh 1000 100 50
./build/novasnapshot --wal-dir data --validator 0 --out data/validator-0-snapshot.txt
./build/novareplay --wal-dir data --validator 0 --validators 4 --faults 1
./build/novastate --wal-dir data --validator 0 --lanes 6 --out data/validator-0-state-manifest.txt
./build/novacatchup --wal-dir data --validator 0 --from-batch 1 --to-batch 10 --out data/validator-0-catchup-plan.txt
