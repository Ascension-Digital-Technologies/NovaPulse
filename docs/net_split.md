# Split network tiles

PulseDancer now runs ingress and egress as separate tile loops:

```text
NetRxTile -> ParseTile -> VerifyTile -> ... -> NetTxTile
```

This avoids a single network loop being responsible for both draining consensus egress and receiving packets. On Linux, the RX side can be started with multiple sockets using SO_REUSEPORT fanout:

```bash
./scripts/run_4node_net_split.sh 10000 100 9100
```

Recommended experimental flags:

```bash
--linux-perf --udp-batch --udp-batch-size 32 \
--net-rx-tiles 2 --net-tx-tiles 2 --reuseport-fanout 2 \
--rx-packet-budget 256 --tx-packet-budget 256
```

The current shared ring is still guarded when multiple RX/TX tiles are enabled. This keeps the devnet safe while preserving the C SPSC ring for the normal single-producer/single-consumer hot path.
