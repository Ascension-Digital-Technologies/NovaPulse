# NovaPulse Adversarial Model v4.5.0

The v4.5.0 correctness milestone focuses on protocol safety under these adversarial cases:

- Byzantine validators equivocate locks.
- Validators send malformed or under-quorum certificates.
- Nodes observe recovery evidence in different orders.
- Network partitions isolate minority validators.
- Conflicting certificates are attempted for the same pulse/cell.
- Restart/rejoin paths must not regress checkpoint or cert high-water marks.

The current executable harness is intentionally small and deterministic.  It does not replace formal verification, but it creates a regression gate so runtime optimizations cannot silently weaken the protocol rules.
