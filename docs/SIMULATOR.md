# Simulator

`novasim` is the full deterministic simulator for the NovaPulse protocol model.

It exercises:

- pulse windows
- green/yellow/red transaction classification
- quorum lock/certificate behavior
- fallback/recovery routing
- equivocation counters
- safety conflict detection
- p50/p95/p99 finality metrics

Run:

```bash
./scripts/sim.sh
```

Custom run:

```bash
./build/novasim --validators 4 --faults 1 --tx 100000 --duration-ms 10000 --seed 45
```

Release-pass condition:

```text
safety_conflicts = 0
status = PASS
```
