# NovaPulse v2.6 Quorum Proof Interface

v2.6 moves certificate proof handling behind a BLS-ready C API:

```text
include/novapulse/c/proof.h
src/hot/proof.c
```

The live backend is still the deterministic compact-tag proof, but the node now
builds and verifies a `np_quorum_proof` object with:

- proof version
- backend kind
- quorum
- validator count
- signer bitmap
- message hash
- fixed proof bytes

This keeps the tile boundary stable for a future BLS/threshold backend while
letting the current devnet reject malformed aggregate tags, wrong signer
bitmaps, unsupported proof backends, under-quorum proofs, and wrong-message
proofs.

## New checks

```text
signer_bitmap within validator set
popcount(signers) >= quorum
all signer keys exist
proof metadata matches expected validator_count/quorum/signers
message_hash matches certificate message
compact proof bytes verify
```

## Batch verification scaffold

`np_proof_batch_verify_compact` verifies multiple certificate proof objects and
returns checked/valid/invalid/malformed counters. The current implementation is a
simple loop; the API exists so a later backend can batch BLS pairings or Ed25519
verification without changing tile routing.
