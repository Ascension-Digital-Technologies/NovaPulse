# NovaPulse v2.6 Networking and Deployment

v2.6 hardens the deployment side of PulseDancer without changing the NovaPulse safety model.

## New operator features

- `--bootstrap host:port` as a clearer alias for adding an initial peer.
- `--peer-config config/node0.peers` for simple multi-server peer files.
- `--network N` and `--epoch N` replay domain checks on validator frames.
- `--session-id N` for explicit operator-controlled session nonces.
- `--require-known-peers` to reject validator frames from endpoints not listed in the node peer config.
- `--peer-throttle-score N` for C hot-path peer scoring throttles.

## Peer config format

```text
network=1
epoch=1
peer=10.0.0.2:9001
bootstrap=10.0.0.3:9002
receipt=10.0.0.10:9100
require_known_peers=true
```

`peer` and `bootstrap` both add gossip targets. `receipt` adds finality receipt targets.

## Anti-replay

VerifyTile now rejects validator frames whose network/epoch do not match local config and keeps a per-shard replay set derived from:

```text
network, epoch, pulse, lane, kind, signer, digest_low, digest_high
```

This does not replace durable certificate replay checks; it protects the live frame path before frames reach the safety-state tiles.

## Peer scoring

The C `np_peer_score` primitive counts good frames, bad frames, duplicates, and repair frames. The node exposes counters for good/bad/throttled/known-peer/replay rejects in the console.

## Repair gossip

Missing-data recovery can now emit `DataRequest` and handle `DataShard` repair responses through RecoverTile. This is still a compact devnet repair path, not a full erasure-coded data layer.
