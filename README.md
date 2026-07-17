# NovaPulse / PulseDancer

**NovaPulse** is an experimental leaderless, pulse-clocked, conflict-cell consensus prototype.
**PulseDancer** is the Firedancer-style tiled C/C++ runtime used to test it.

This repository is intended as a **GitHub-ready devnet prototype with a full simulator**, not production BFT software.

## Current release scope

This release includes:

- full deterministic simulator
- local 4-validator signed UDP devnet
- transaction flooder with finality receipts
- correctness/invariant test harness
- C hot-path primitives for rings, frames, crypto helpers, routing, state, checkpoints, ingress/egress, QoS, and edge guard
- C++ orchestration for simulator, node, flooder, replay, snapshots, checkpoints, state manifests, and reporting tools
- JSON metrics endpoint
- checkpoint/replay/state tooling
- GitHub CI workflow
- release-safe `.gitignore` and key handling

## What this is not

NovaPulse / PulseDancer is **not production-ready** and should not be used with real funds or critical infrastructure.

Known prototype boundaries:

- no external security audit
- no complete formal proof
- no production storage backend
- no production BLS threshold backend
- active dataplane is portable UDP
- io_uring / AF_XDP paths are scaffolds or experiment boundaries

## Repository layout

```text
apps/       CLI apps: node, simulator, flooder, keygen, replay, state, checkpoint tools
config/     local devnet and server config templates
docs/       protocol, devnet, simulator, safety, deployment, and runtime notes
include/    public C/C++ headers
scripts/    build, test, devnet, benchmark, correctness, and release scripts
src/        C hot-path modules and C++ simulator/core implementation
tests/      unit, correctness, invariant, and hot-path tests
keys/       generated local key material; private keys are not committed
```

## Requirements

- CMake 3.20+
- C11 compiler
- C++20 compiler
- OpenSSL development package recommended for Ed25519 support
- Ninja recommended, but not required

Ubuntu example:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build libssl-dev python3 curl
```

## Quick start

```bash
./scripts/build.sh
./scripts/test.sh
./scripts/correctness_gate.sh
```

Run the simulator:

```bash
./scripts/sim.sh
# or
./build/novasim --tx 100000 --duration-ms 10000 --seed 45
```

Run a signed 4-node local devnet:

```bash
./scripts/keygen_4node.sh
./scripts/run_4node_config.sh 10000 100 100
```

The devnet script starts four validators, floods transactions, waits for finality receipts, writes benchmark reports, checks metrics endpoints, and runs checkpoint convergence checks.

## Main binaries

```text
novasim           deterministic consensus simulator
novanode          local/WAN-style validator node prototype
novaflood         transaction flooder + finality receipt tracker
novakeygen        local validator key/genesis generator
novareplay        WAL replay verifier
novasnapshot      finality snapshot tool
novastate         state manifest/checkpoint-root tool
novacheckpoint    checkpoint chain verifier
novacatchup       cert range catch-up planner
novanetbench      UDP/sendmmsg network benchmark
novaedge          edge guard report tool
```

## Correctness gate

The correctness gate runs the core safety checks:

```bash
./scripts/correctness_gate.sh
```

It covers:

- quorum intersection assumptions
- partition safety feasibility
- Byzantine matrix checks
- deterministic recovery convergence
- conflicting-certificate rejection
- simulator safety check

## Devnet metrics

Config nodes expose:

```text
GET /healthz
GET /metrics
```

Example:

```bash
./scripts/metrics.sh http://127.0.0.1:9900/metrics
```

## Key handling

Private validator keys are generated locally and ignored by Git:

```bash
./scripts/keygen_4node.sh
```

Never commit `keys/validator-*.key`.

## Recommended GitHub release checklist

```bash
./scripts/github_release_check.sh
```

This builds, tests, runs the correctness gate, runs the simulator, and confirms that generated private keys are not present in the working tree.

## License

MIT. See [`LICENSE`](LICENSE).

## Documentation

Use the [documentation index](docs/README.md) to find protocol, simulator, devnet, networking, recovery, and performance material.
