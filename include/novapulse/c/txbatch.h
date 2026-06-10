#ifndef NOVAPULSE_C_TXBATCH_H
#define NOVAPULSE_C_TXBATCH_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Per-source TX batching helper.
 *
 * This module is intentionally transport-neutral. A TX tile can use it to
 * decide how many frames to drain from one producer ring before rotating to the
 * next source, and when a per-source batch should be flushed. It performs no
 * allocation and owns no sockets.
 */
#define NP_TXBATCH_MAX_SOURCE_BATCH 256u

typedef struct np_txbatch_policy {
    uint32_t enabled;
    uint32_t max_frames;
    uint32_t max_bytes;
    uint64_t max_delay_ns;
} np_txbatch_policy;

typedef struct np_txbatch_state {
    uint32_t frames;
    uint32_t bytes;
    uint32_t source_id;
    uint64_t first_ns;
    uint64_t flushes;
    uint64_t digest;
} np_txbatch_state;

void np_txbatch_policy_default(np_txbatch_policy* out);
uint32_t np_txbatch_clamp_frames(uint32_t requested);
void np_txbatch_reset(np_txbatch_state* state, uint32_t source_id, uint64_t now_ns);
int np_txbatch_add(np_txbatch_state* state, const np_txbatch_policy* policy, uint32_t bytes, uint64_t now_ns);
int np_txbatch_should_flush(const np_txbatch_state* state, const np_txbatch_policy* policy, uint64_t now_ns);
uint64_t np_txbatch_plan_digest(uint32_t tx_tiles, uint32_t source_rings, const np_txbatch_policy* policy);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_TXBATCH_H */
