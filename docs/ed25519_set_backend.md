# NovaPulse v4.6.0 Ed25519-Set Certificate Backend

v4.6.0 adds a stricter multisignature certificate path for NovaPulse quorum certificates.

## What changed

The new C hot-path module is:

```text
include/novapulse/c/multisig.h
src/hot/multisig.c
```

It defines a fixed-size `np_multisig_certificate` with:

```text
version
validator_count
quorum
signer_bitmap
message_hash
one signature slot per validator
```

This is intentionally **not** BLS aggregation. It is a strict Ed25519-set certificate form: every signer in the bitmap must have a valid signature over the same certificate message, and every signer must exist in the genesis validator public-key registry.

## Backend modes

```text
compact        Development compact proof tag.
ed25519-set    Strict multisig certificate manifest mode plus standalone signature-set verifier.
bls-ready      Registered placeholder; unavailable until a real BLS backend is linked.
```

The live node can be started with:

```bash
./build/novanode --config config/node0.conf --proof-backend ed25519-set
```

In v4.6.0, the live certificate payload still carries a compact 32-byte proof manifest for gossip compatibility. The full Ed25519-set verifier is available as a C API and test harness, and the validator frame path continues to verify signed lock/cert/recovery frames before safety-state tiles accept them.

## Safety checks

`multisigtest` verifies:

```text
valid 3-of-4 quorum signatures pass
tampered signature fails
under-quorum bitmap fails
unknown signer fails
manifest hash changes with certificate content
ed25519-set proof backend parses/builds/verifies
```

## Production note

When OpenSSL Ed25519 is available, the crypto backend reports `openssl-ed25519` and `ed25519-set` is marked production-grade by the backend registry. Without OpenSSL, the project still builds using the development hash-signature fallback, but that fallback is not production cryptography.
