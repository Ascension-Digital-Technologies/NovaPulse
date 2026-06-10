#ifndef NOVAPULSE_C_CHECKPOINT_H
#define NOVAPULSE_C_CHECKPOINT_H

#include <stdint.h>
#include "novapulse/c/state.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_CHECKPOINT_MAX_VALIDATORS 64u

typedef struct np_checkpoint_record {
    uint64_t epoch;
    uint64_t sequence;
    uint64_t from_batch;
    uint64_t to_batch;
    uint64_t state_root_low;
    uint64_t state_root_high;
    uint64_t cert_root_low;
    uint64_t cert_root_high;
    uint64_t checkpoint_root_low;
    uint64_t checkpoint_root_high;
    uint64_t total_tx;
    uint64_t signer_bitmap;
} np_checkpoint_record;

typedef struct np_checkpoint_vote {
    uint64_t epoch;
    uint64_t sequence;
    uint64_t from_batch;
    uint64_t to_batch;
    uint64_t state_root_low;
    uint64_t state_root_high;
    uint64_t cert_root_low;
    uint64_t cert_root_high;
    uint16_t signer;
} np_checkpoint_vote;

typedef struct np_checkpoint_cert {
    np_checkpoint_record record;
    uint32_t validator_count;
    uint32_t quorum;
    uint32_t vote_count;
    uint32_t valid;
} np_checkpoint_cert;

uint64_t np_checkpoint_root_low(const np_checkpoint_record* record);
uint64_t np_checkpoint_root_high(const np_checkpoint_record* record);
void np_checkpoint_record_build(uint64_t epoch, uint64_t sequence, uint64_t from_batch, uint64_t to_batch,
                                const np_state_checkpoint* state, uint64_t cert_root_low, uint64_t cert_root_high,
                                uint64_t signer_bitmap, np_checkpoint_record* out);
int np_checkpoint_vote_matches_record(const np_checkpoint_vote* vote, const np_checkpoint_record* record);
int np_checkpoint_cert_build(const np_checkpoint_vote* votes, uint32_t vote_count, uint32_t validator_count,
                             uint32_t quorum, np_checkpoint_cert* out);
int np_checkpoint_cert_verify(const np_checkpoint_cert* cert);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_CHECKPOINT_H */
