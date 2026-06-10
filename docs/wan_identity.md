# NovaPulse / PulseDancer v3.0 WAN identity

v3.0 adds the first signed WAN peer identity layer around the existing validator-frame authentication path.

## What changed

- Nodes can advertise a public address with `advertised_address=` or `--advertised-address`.
- `PeerHello` and `PeerStatus` now carry a signed `PeerAdvertPayload`.
- The payload binds network, epoch, validator id, session nonce, advertised address, public key, and a WAN identity digest.
- VerifyTile rejects peer advertisements whose signer, network, epoch, or identity digest does not match.
- Peer quality is bucketed with a C hot-path `wan` primitive: excellent, good, fair, bad, or quarantined.
- Discovered peers can be appended to `discovered_peer_file=` and compacted with `novapeers`.

## Config

```text
advertised_address=203.0.113.10:9000
peer_exchange=true
discovered_peer_file=data/validator-0-discovered.peers
quarantine_score=-500
quarantine_ms=30000
latency_quarantine_us=1500000
```

## Test

```bash
./scripts/bench_wan_identity.sh 2000 100 100
./scripts/export_discovered_peers.sh
```

## Boundary

This is not full NAT traversal. It is signed address advertisement, peer quality scoring, quarantine, and config export. Real NAT traversal or relay negotiation should be a later transport-layer feature.
