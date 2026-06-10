# NovaPulse v2.6 WAN Devnet Notes

v2.6 keeps static peer configuration but makes it friendlier for multi-server testing:

- `config/server-template.conf` includes remote placeholders.
- `scripts/wan_4node_template.sh` prints the per-server commands.
- `scripts/forever_node.sh` restarts nodes and keeps logs.
- `/metrics` exposes JSON for remote monitoring.
- `novasnapshot` and `--snapshot-file` support restart/rejoin safety checks.
- `--cert-backfill-ms` periodically emits a lightweight cert/data repair request so peers exercise repair gossip during long-running tests.

Suggested server flow:

```bash
./scripts/build.sh
./scripts/keygen_4node.sh
cp config/server-template.conf config/node0.remote.conf
# edit bind/bootstrap/peer lines for the machine
./scripts/forever_node.sh config/node0.remote.conf
```

For honest numbers, run the flooder from a separate machine and collect per-node `/metrics` snapshots before and after the test.
