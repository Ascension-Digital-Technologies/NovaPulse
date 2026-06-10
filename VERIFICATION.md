# Verification

The GitHub release package was verified from the cleaned source tree before packaging.

## Build

```text
cmake -S . -B build -GNinja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
PASS
```

## Unit and correctness tests

```text
ctest --test-dir build --output-on-failure
100% tests passed, 0 tests failed out of 33
```

## Correctness gate

```text
./scripts/correctness_gate.sh
100% tests passed, 0 tests failed out of 5
NovaPulse / PulseDancer simulator v4.6.0
safety_conflicts    0
status              PASS
```

## Local devnet smoke

```text
./scripts/run_4node_config.sh 200 100 100
NovaPulse flooder v4.6.0
batches_final     2/2
status            PASS
checkpoint_converged
```

Generated keys, logs, data, reports, and build artifacts were removed before packaging.
