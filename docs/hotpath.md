# PulseDancer C Hot Path

PulseDancer uses C for the lowest-level runtime pieces where predictable memory layout and tiny call surfaces matter most.

## C modules

```text
include/novapulse/c/abi.h
include/novapulse/c/hash.h
include/novapulse/c/ring.h
include/novapulse/c/slab.h
include/novapulse/c/frame.h
include/novapulse/c/metrics.h

src/hot/hash.c
src/hot/ring.c
src/hot/slab.c
src/hot/frame.c
src/hot/metrics.c
```

## Rules

- no allocation inside C hot-path functions
- no logging inside C hot-path functions
- no exceptions
- caller owns memory
- power-of-two ring capacities
- fixed-size wire frame header
- acquire/release atomics for rings
- relaxed atomics for metrics counters
- C++ includes the C ABI through compatible atomic typedefs

## Current integration

v0.4 routes the live UDP node through the C hot path:

```text
UDP packet bytes
  -> C frame decode
  -> C ring handoff
  -> C hash/digest check
  -> C ring handoff
  -> C frame encode
  -> UDP broadcast
```

The simulator still uses the C hash/slab primitives, and `hotpathtest` covers the C ring, slab, hash, frame, and metrics primitives.
