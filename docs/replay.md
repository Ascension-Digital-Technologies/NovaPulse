# NovaPulse v2.6 Restart Replay

v2.6 adds startup replay for append-only certificate WAL artifacts.

On startup, `novanode` reads:

```text
data/validator-N-cert-index.wal
data/validator-N-certs.wal
```

The FinalityTile seeds its duplicate/replay rejection set from the cert index before processing live certificates. This prevents a restarted validator from forgetting certificates it has already finalized locally.

New flags:

```bash
--no-replay    # start without loading prior cert-index/certs WAL
--wal-sync     # flush WAL records after each write for stronger local restart tests
```

`novareplay` verifies the persisted index without starting a node:

```bash
./build/novareplay --wal-dir data --validator 0 --validators 4 --faults 1
```

This is not yet a complete durable state snapshot. It is a safety-focused replay layer for finalized certificate identity and duplicate rejection.
