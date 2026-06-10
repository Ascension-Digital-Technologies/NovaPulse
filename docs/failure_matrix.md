# Failure matrix

The failure matrix is the v4.0.0 operator-grade stability harness. It combines normal, lossy, delayed, proof-adversarial, repair-gossip, hot-cell, and rejoin runs into one JSON summary.

```bash
./scripts/soak_fault_matrix.sh 2000
cat reports/failure_matrix_summary.json
```

The matrix does not hide partial runs. Fault scripts may intentionally degrade finality or generate recovery traffic, but the summary must still show no hard test failure for the matrix to pass.
