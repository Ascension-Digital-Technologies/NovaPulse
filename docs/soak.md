# NovaPulse v2.6 Soak Reporting

The soak scripts collect each node metrics endpoint and summarize the cluster with `novasoakreport`.

```bash
./scripts/soak_4node.sh 60000 100 100
./build/novasoakreport --out reports/soak_summary.json reports/node0_metrics.json reports/node1_metrics.json reports/node2_metrics.json reports/node3_metrics.json
```

The report aggregates finalized transactions, executed transactions, certificates, peer bad frames, and repair gossip activity.
