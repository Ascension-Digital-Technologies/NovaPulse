#ifndef NOVAPULSE_C_STATE_H
#define NOVAPULSE_C_STATE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NP_STATE_MAX_LANES 64u

typedef struct np_state_delta {
    uint16_t lane;
    uint16_t op;
    uint32_t flags;
    uint64_t batch;
    uint64_t cell;
    uint64_t tx_count;
    uint64_t digest_low;
    uint64_t digest_high;
} np_state_delta;

typedef struct np_state_lane {
    uint64_t height;
    uint64_t tx_count;
    uint64_t root_low;
    uint64_t root_high;
} np_state_lane;

typedef struct np_state_checkpoint {
    uint64_t checkpoint;
    uint64_t global_low;
    uint64_t global_high;
    uint64_t total_tx;
    uint64_t max_height;
} np_state_checkpoint;

void np_state_lane_init(np_state_lane* lane);
void np_state_apply_delta(np_state_lane* lane, const np_state_delta* delta);
void np_state_checkpoint_build(const np_state_lane* lanes, uint32_t lane_count, uint64_t checkpoint, np_state_checkpoint* out);
int np_state_checkpoint_equal(const np_state_checkpoint* a, const np_state_checkpoint* b);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_STATE_H */
