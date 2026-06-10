# NovaPulse v2.6 Rejoin and Snapshot Flow

v2.6 adds a restart/rejoin helper path around the append-only WALs.

The node already replays `validator-N-cert-index.wal` and `validator-N-certs.wal` at startup. The new `novasnapshot` tool creates a compact text snapshot containing replay keys, finalized transaction count, max batch, recovery certificate count, and evidence count.

```bash
./build/novasnapshot --wal-dir data --validator 0 --out data/validator-0-snapshot.txt
./build/novanode --config config/node0.conf --snapshot-file data/validator-0-snapshot.txt
```

Snapshot files are intentionally simple and auditable:

```text
version=4.0.0
validator=0
certs=100
unique_keys=100
tx_finalized=10000
key=123456789
```

This is not a full state snapshot yet. It is a finality/replay snapshot that lets a validator prove it remembers finalized certificate keys before rejoining a devnet.
