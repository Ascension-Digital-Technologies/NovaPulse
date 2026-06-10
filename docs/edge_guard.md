# Edge Guard

Edge Guard is the v3.9 network-edge policy layer. It does not replace ingress, egress, or QoS modules. It summarizes their pressure into one deterministic abuse score and quarantine decision.

## Design goals

- Keep malformed floods away from ParseTile / VerifyTile.
- Keep low-priority traffic from starving consensus frames.
- Persist quarantine transitions to a small WAL.
- Expose a single digest for operator dashboards and tests.
- Stay socket-free and transport-neutral.

## Typical devnet flags

```bash
--linux-perf --udp-batch \
--ingress-protection --peer-egress-queues --transport-qos \
--edge-guard --edge-wal-file data/validator-0-edge.wal
```

## Metrics

The JSON metrics endpoint now includes:

- `edge_guard`
- `edge_events`
- `edge_penalties`
- `edge_quarantined`
- `edge_score`
- `edge_persist_writes`
- `edge_digest`
