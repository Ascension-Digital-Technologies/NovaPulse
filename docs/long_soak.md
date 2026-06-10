# Long soak testing

v4.0.0 adds long-duration soak profiles for local or server deployments.

```bash
./scripts/soak_1h.sh
./scripts/soak_6h.sh
```

For short validation runs, override the duration:

```bash
SECONDS_TOTAL=60 TX_PER_BURST=2000 ./scripts/soak_1h.sh
```

Metrics can be sampled while nodes run:

```bash
./scripts/collect_timeseries.sh reports/timeseries 60 1
```

The collected files are regular node metrics JSON, so external systems can archive or graph them without a special protocol.
