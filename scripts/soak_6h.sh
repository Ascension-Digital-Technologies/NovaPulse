#!/usr/bin/env bash
set -euo pipefail
# Six-hour profile. Override SECONDS_TOTAL for lab validation.
SECONDS_TOTAL=${SECONDS_TOTAL:-21600} ./scripts/soak_1h.sh
