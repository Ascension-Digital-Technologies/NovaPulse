# Linux Runtime Layout

PulseDancer v3.2 separates the runtime plan from the application loop. The C planner creates a deterministic tile/core/NUMA/budget map so the C++ orchestration layer can keep policy out of hot-path logic.

Recommended local test:

```bash
./scripts/build.sh
./scripts/test.sh
./scripts/bench_runtime_layout.sh 5000 256
./scripts/run_4node_runtime_layout.sh 1000 100 9100
```

Useful node flags:

```bash
--linux-perf --udp-batch --udp-batch-size 32 \
--net-rx-tiles 1 --net-tx-tiles 1 --reuseport-fanout 1 \
--rx-packet-budget 256 --tx-packet-budget 256 \
--numa-aware --numa-node 0 --kernel-bypass
```

The active transport remains UDP. `--iouring-udp` and `--afxdp` only select the experimental boundary and report OS capability.
