# NovaPulse v2.6 Compact Certificate Tag

The compact aggregate tag remains the local devnet proof primitive under:

```text
include/novapulse/c/aggregate.h
src/hot/aggregate.c
```

In v2.6, node code no longer calls this layer directly for certificate
validity. It is wrapped by the BLS-ready quorum proof API:

```text
include/novapulse/c/proof.h
src/hot/proof.c
```

The compact tag binds:

- certificate message bytes
- signer bitmap
- validator public keys

It is **not** a production BLS threshold signature. It exists so the runtime can
exercise compact certificate wiring, malformed proof rejection, and proof-gossip
behavior while preserving a stable interface for a later real aggregate
signature backend.
