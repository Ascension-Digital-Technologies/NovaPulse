# NovaPulse Recovery Convergence v4.5.0

Recovery finalization is used when Green fast-path finality is unsafe or unavailable.

## Deterministic winner rule

Every candidate outcome is converted to a recovery sort key:

```text
RecoverySortHash(tx, cell, order_hash)
```

The candidate with the smallest key wins.  If keys tie, the lower transaction id wins.

## Required property

If honest nodes receive the same recovery evidence set, then all honest nodes compute the same winner even if their local arrival order differs.

The `recoveryconvergencetest` directly checks this property.
