# NovaPulse v2.6 Identity and Signatures

v2.6 introduces validator identity at the frame layer.

## Files

`novakeygen` produces:

```text
keys/genesis.txt
keys/validator-N.key
```

The genesis file is the public registry used by every node. Each validator key file contains only that validator's private key and public key.

## Signed frame model

Validator-originated frames carry a 64-byte signature trailer after the normal payload:

```text
FrameHeader | Payload | Signature64
```

The header's `payload_size` remains the payload length. This keeps older parsing simple while allowing the VerifyTile to check the additional trailer.

Signed validator frames include:

```text
PeerHello
PeerStatus
PulseFrame
CellLock
PulseCertificate
RecoveryFrame
RecoveryVote
RecoveryCertificate
EquivocationProof
ConflictProof
FinalReceipt
```

Client `TxBatch` packets are not validator-signed in v2.6; transaction-level signatures belong to the execution/auth layer.

## Backend

CMake uses OpenSSL Ed25519 when OpenSSL is available. If OpenSSL is missing, the project falls back to a development hash-signature backend so CI and simple Windows builds can still exercise the signed-frame pipeline. The fallback is intentionally labeled `dev-hash-signature` and is not production-safe.

## Verification rule

`VerifyTile` rejects a validator frame if:

```text
signer id is outside the genesis validator set
public key is missing
signature trailer is missing
signature does not verify over FrameHeader + Payload
```

Rejected frames never reach LockTile, CertTile, FinalityTile, or RecoverTile.
