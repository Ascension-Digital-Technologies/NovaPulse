# Local Devnet

The local devnet runs four signed validators on loopback UDP ports.

## Run

```bash
./scripts/keygen_4node.sh
./scripts/run_4node_config.sh 10000 100 100
```

The script:

1. builds the project if needed,
2. generates local validator keys,
3. starts four `novanode` processes,
4. runs `novaflood`,
5. collects finality receipts,
6. checks JSON metrics endpoints,
7. runs checkpoint convergence checks.

## Ports

```text
validator 0 UDP 9000 metrics 9900
validator 1 UDP 9001 metrics 9901
validator 2 UDP 9002 metrics 9902
validator 3 UDP 9003 metrics 9903
flooder receipt listener 9100
```

## Notes

The active transport is portable UDP. Linux batching and kernel-bypass options are experimental/probing boundaries.
