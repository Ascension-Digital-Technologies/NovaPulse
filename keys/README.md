# Runtime keys

Generated validator keys are intentionally **not committed**.

Create local devnet keys with:

```bash
./scripts/keygen_4node.sh
```

This generates:

```text
keys/genesis.txt
keys/validator-0.key
keys/validator-1.key
keys/validator-2.key
keys/validator-3.key
```

Do not commit private validator key files.
