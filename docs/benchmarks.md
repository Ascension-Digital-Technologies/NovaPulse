# Benchmark Harness v2.6

The flooder can now emit JSON and CSV reports.

```bash
./scripts/bench_4node.sh 100000 100 100
./scripts/bench_hotcell.sh 20000 100 100
./scripts/bench_latency.sh 10000 100 100 750
```

Reports are written to `reports/*.json` and `reports/*.csv`.

Tracked fields:

- tx sent
- packets sent
- receipt packets
- finalized batches
- elapsed seconds
- send TPS
- finalized TPS
- p50/p95/p99 finality latency
- status

The benchmark is client-observed: finality latency is measured from the flooder send timestamp to receipt arrival.
