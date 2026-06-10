# Safety Notes v2.6

## Certificate validity

A certificate is accepted only when:

1. signer bitmap contains at least `2f + 1` unique validators;
2. every signer is inside the configured validator set;
3. payload digest matches the frame digest;
4. replay key has not already been finalized;
5. the certificate passes the local epoch/network/lane checks used by the frame parser.

## Lock safety

`LockTile` keeps a local conflict-cell lock table and refuses incompatible locks for the same `(epoch, pulse, lane, cell)` domain.

## Recovery safety

Recovery evidence is append-only. Votes are collected by `(batch, cell, lane, reason)`. A recovery certificate is emitted only after quorum.

## Current limitation

The project remains a devnet prototype. The signature backend is still digest-based/test-only; production BFT would require real public-key signatures or threshold signatures, validator-set transition proofs, durable state snapshots, and stronger network identity binding.
