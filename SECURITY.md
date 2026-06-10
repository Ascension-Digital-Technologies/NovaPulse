# Security Policy

NovaPulse / PulseDancer is a research/devnet prototype.

Do not use this software with real funds, production validator keys, or critical infrastructure.

## Reporting issues

Please open a private security advisory or contact the maintainers before publicly disclosing issues involving:

- signature verification bypasses
- malformed frame crashes
- certificate/recovery/checkpoint safety violations
- replay or peer-authentication bypasses
- state divergence or checkpoint divergence

## Current security status

- No external audit has been completed.
- The compact proof backend is for development/testing only.
- The Ed25519-set path is stricter but still part of a research prototype.
- BLS/threshold proof support is a future backend boundary, not a production implementation in this release.
