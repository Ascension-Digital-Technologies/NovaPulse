# Contributing

Thanks for checking out NovaPulse / PulseDancer.

Before opening a pull request, run:

```bash
./scripts/github_release_check.sh
```

Code style guidelines:

- Keep hot-path C modules small and deterministic.
- Avoid heap allocation in hot-path helpers.
- Keep safety-state changes covered by tests.
- Add docs for new CLI flags and message types.
- Do not commit generated validator private keys or runtime WAL files.

Useful checks:

```bash
./scripts/build.sh
./scripts/test.sh
./scripts/correctness_gate.sh
./scripts/run_4node_config.sh 1000 100 100
```
