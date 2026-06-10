# NovaPulse / PulseDancer v2.6 Deployment Notes

v2.6 adds a production-style `--config` path, JSON metrics HTTP, local multi-node config templates, and a forever-node launcher.

## Local config run

```bash
./scripts/build.sh
./scripts/run_4node_config.sh 10000 100 100
```

Each local node uses `config/nodeN.conf` and exposes metrics on ports `9900..9903`.

```bash
./scripts/metrics.sh http://127.0.0.1:9900/metrics
```

## Forever node

```bash
./scripts/forever_node.sh config/node0.conf
```

The launcher restarts the node if it exits and appends logs under `logs/`.

## Multi-server template

Copy `config/server-template.conf` and replace placeholder peer IPs. Keep the same `keys/genesis.txt` on every validator, but only place each validator's private key on its own server.

```bash
./scripts/wan_4node_template.sh config/node0-prod.conf
```

## Metrics endpoints

- `GET /healthz` returns `ok`.
- `GET /metrics` returns JSON counters such as finalized transactions, certificates, recovery counts, peer scores, and invalid signatures/certs.

This is still a research devnet, not a production BFT deployment.
