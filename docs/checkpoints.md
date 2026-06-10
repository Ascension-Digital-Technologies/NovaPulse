# NovaPulse v2.7 Checkpoint Chain

v2.7 adds a lightweight checkpoint chain on top of finalized certificates and deterministic state deltas.

A checkpoint binds:

- epoch
- checkpoint sequence
- finalized batch range
- state checkpoint root
- certificate history root
- signer bitmap
- checkpoint root

The live node writes `data/validator-N-checkpoints.wal` whenever `checkpoint_every_batches` is reached. The standalone builder can rebuild the checkpoint chain from WALs:

```bash
./build/novacheckpoint --wal-dir data --validator 0 --validators 4 --faults 1 --lanes 6 --interval 5 --out reports/validator-0-checkpoints.txt
```

The checkpoint C API is in:

```text
include/novapulse/c/checkpoint.h
src/hot/checkpoint.c
```

This is still a research checkpoint certificate format. It is designed to become the anchor for live rejoin, pruning, and snapshot sync in the next update.
