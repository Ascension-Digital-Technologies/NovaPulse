# Edge abuse reports

`novaedge` reads `validator-N-edge.wal` and emits a JSON report with per-peer score, penalties, quarantine count, and digest.

```bash
./build/novaedge --wal data/validator-0-edge.wal --out reports/validator-0-edge-report.json
```

Use this with:

```bash
./scripts/bench_edge_matrix.sh 1000 100
```
