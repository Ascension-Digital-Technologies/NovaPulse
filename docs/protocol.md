# NovaPulse / PulseDancer Protocol v2.6

NovaPulse is a leaderless, pulse-clocked, conflict-cell consensus prototype. PulseDancer is the tiled runtime implementation.

## v2.6 hardening model

The live devnet now treats certificates as strict validator-set artifacts:

- `n >= 3f + 1`
- quorum is `2f + 1`
- signer IDs must be inside the genesis validator set
- signer bitmaps must not include unknown validators
- certificate payload digests must match the frame digest
- replayed finality certificates are rejected by a deterministic replay key
- certificate and recovery artifacts are appended to WAL files

## Frame classes

- `TxBatch`
- `PulseFrame`
- `CellLock`
- `PulseCertificate`
- `FinalReceipt`
- `RecoveryFrame`
- `RecoveryVote`
- `RecoveryCertificate`
- `EquivocationProof`
- `ConflictProof`

## Fast path

`TxBatch -> VerifyTile -> DataTile -> PulseTile -> LockTile -> CertTile -> FinalityTile -> ExecuteTile`

The fast path still finalizes only Green batches. Yellow/Red paths are routed into recovery.

## Recovery path

Recovery is now vote-based:

`RecoveryFrame -> RecoveryVote -> RecoveryCertificate`

The recovery certificate currently records the signer bitmap and evidence in WAL. It is still an experimental repair path, not yet a complete production-grade reconfiguration/re-execution protocol.
