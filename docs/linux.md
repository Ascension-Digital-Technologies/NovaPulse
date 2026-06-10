# Linux Performance Hooks v2.6

PulseDancer now includes best-effort C hot-path Linux helpers:

- `np_linux_mlock_current`
- `np_linux_tune_udp_socket`
- `np_linux_enable_reuseport`
- `np_linux_detect_hugepage_kb`

Node flags:

```bash
--linux-perf
--mlock
--busy-poll-us 50
--socket-rxbuf 4194304
--socket-txbuf 4194304
```

These are best-effort only. If the OS rejects a setting, the node continues to run.
