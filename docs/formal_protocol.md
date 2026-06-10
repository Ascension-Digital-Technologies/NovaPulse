# NovaPulse Formal Protocol Specification v4.5.0

NovaPulse is a leaderless, pulse-clocked, conflict-cell BFT protocol.  The protocol finalizes a deterministic order for one conflict cell inside one `(epoch, pulse, lane)` slot.  Global ordering is not the fast path; conflict-cell finality is.

## System model

- Validators: `n >= 3f + 1`.
- Fast quorum: `q = 2f + 1`.
- Fault model: up to `f` Byzantine validators.
- Safety: required at all times under the fault bound.
- Liveness: expected after partial synchrony stabilizes.

## Consensus objects

### PulseFrame

A validator's signed commitment to its local pulse view:

```text
PulseFrame(epoch, pulse, lane, tx_root, availability_root, conflict_root, frontier_root, signer)
```

### CellLock

A validator's signed fast-path lock for one conflict cell:

```text
CellLock(epoch, pulse, lane, tx, cell, order_hash, signer)
```

### PulseCertificate

A finality proof formed from `2f + 1` compatible `CellLock` messages:

```text
PulseCertificate(epoch, pulse, lane, tx, cell, order_hash, signer_bitmap)
```

## Compatibility

Two locks are compatible only when they match on:

```text
epoch, pulse, lane, tx, cell, order_hash
```

Two certificates conflict when they match on:

```text
epoch, pulse, lane, cell
```

but differ on `order_hash`.

## Honest signing rule

An honest validator MUST NOT sign two incompatible locks for the same `(epoch, pulse, lane, cell)`.

This is the central NovaPulse safety rule.

## Fast finality rule

A certificate is valid only if:

1. signer count is at least quorum,
2. every signer is in the active validator set,
3. every lock signs the same compatible key,
4. the message belongs to the current network and epoch,
5. no replayed or duplicate signer is accepted.

## Recovery rule

Yellow/conflicting transactions are finalized by deterministic recovery.  All honest nodes sort the same evidence set using `RecoverySortHash(candidate)` and select the same winner.  Recovery certificates become finality receipts for non-fast-path transactions.

## Checkpoints

Checkpoint roots bind finalized certificate history and state roots over a pulse/batch interval.  A node may rejoin from a checkpoint only when the checkpoint root and signer quorum are valid.
