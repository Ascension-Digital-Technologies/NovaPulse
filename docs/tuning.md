# NovaPulse Tuning v0.1

Suggested first values:

```text
pulse_ms=40
fast_window_ms=120
fallback_ms=500
validators=4
faults=1
quorum=3
```

## Development Layout

```text
core 0  net
core 1  parse
core 2  verify
core 3  classify
core 4  pulse
core 5  lock
core 6  cert/finality
core 7  execute/store/metrics
```

## Production Direction

- Linux first
- huge pages
- mlockall
- io_uring storage path
- AF_XDP network path
- CPU isolation
- NUMA-aware workspaces
