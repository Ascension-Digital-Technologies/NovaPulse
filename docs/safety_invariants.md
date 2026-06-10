# NovaPulse Safety Invariants v4.5.0

This document maps protocol rules to executable tests.

## I1: Quorum intersection

For `n = 3f + 1` and `q = 2f + 1`, any two quorums intersect in at least `f + 1` validators.  Since at most `f` are Byzantine, at least one honest validator is in the intersection.

Covered by:

- `invarianttest`
- `byzantinematrixtest`
- `conflictcerttest`

## I2: No honest incompatible double-sign

An honest validator cannot sign two different `order_hash` values for the same `(epoch, pulse, lane, cell)`.

Covered by:

- `invarianttest`
- `byzantinematrixtest`

## I3: No conflicting certificates

Two certificates for the same `(epoch, pulse, lane, cell)` with different `order_hash` values are invalid as a pair.  Creating both would require an honest validator in the quorum intersection to have double-signed.

Covered by:

- `conflictcerttest`
- `byzantinematrixtest`

## I4: Partition safety

A partition without quorum cannot finalize.  A majority-side quorum may finalize, but the minority side cannot create a conflicting valid certificate.

Covered by:

- `partitiontest`

## I5: Deterministic recovery convergence

Given the same recovery evidence set, honest nodes must select the same recovery winner regardless of observation order.

Covered by:

- `recoveryconvergencetest`

## I6: Sequential same-cell progress

A cell may be updated in a later pulse.  Safety forbids conflicting certificates inside the same pulse/cell slot, not all future writes to the same cell.

Covered by:

- `invarianttest`
