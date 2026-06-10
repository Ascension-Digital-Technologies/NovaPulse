# NovaPulse v2.6 Pluggable Proof Backend

v2.6 adds a C hot-path proof backend boundary:

```text
include/novapulse/c/proof_backend.h
src/hot/proof_backend.c
```

The live backend is still `compact`, which is a deterministic development proof tag. It is useful for tile plumbing, malformed-proof tests, gossip dedupe tests, and replay behavior. It is not a production threshold signature.

`bls-ready` is registered as a backend kind but intentionally reports unavailable until an audited BLS/threshold implementation is linked in. The node refuses to start with `--require-signatures --proof-backend bls-ready` so operators cannot accidentally treat a stub as production cryptography.

New node flags:

```bash
--proof-backend compact|bls-ready
--corrupt-proof-every N
```

The corrupt-proof flag is adversarial-only. It flips one byte of every Nth certificate proof after local proof construction. FinalityTile must reject those certificates before finalized state is advanced.

## v4.6.0 ed25519-set backend

v4.6.0 adds `ed25519-set` as a stricter multisig certificate backend direction. It is backed by `np_multisig_certificate` in `include/novapulse/c/multisig.h` and validates every signer signature independently. The live node accepts `--proof-backend ed25519-set` for the certificate proof manifest path while signed validator frames remain mandatory for strict-auth devnets.
