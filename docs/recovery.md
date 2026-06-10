# Recovery Voting v2.6

Recovery has been promoted from evidence-only to vote/certificate flow.

## Reasons

- `1`: Yellow fallback
- `2`: conflict/hot-cell evidence
- `3`: data availability failure
- `4`: Red rejection
- `5`: equivocation evidence

## WAL files

Per validator:

- `validator-N-locks.wal`
- `validator-N-certs.wal`
- `validator-N-cert-index.wal`
- `validator-N-evidence.wal`
- `validator-N-recovery-certs.wal`
