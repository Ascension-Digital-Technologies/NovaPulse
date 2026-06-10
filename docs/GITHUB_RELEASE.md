# GitHub Release Notes

Recommended tag:

```text
v4.6.0-devnet
```

Recommended release title:

```text
NovaPulse / PulseDancer Devnet Prototype
```

## Release summary

This release provides a GitHub-ready research devnet prototype with:

- deterministic consensus simulator
- signed 4-node local UDP devnet
- finality receipt flooder
- correctness/invariant gate
- checkpoint/replay/state tooling
- C hot-path runtime primitives
- C++ node/simulator orchestration
- metrics endpoint and benchmark scripts

## Pre-release checks

```bash
./scripts/github_release_check.sh
```

Expected:

```text
status PASS
```

## Safety status

This release is a research/devnet prototype. It is not production BFT software and has not been externally audited.
