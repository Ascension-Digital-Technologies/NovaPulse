#include "novapulse/c/state.h"
#include "novapulse/c/hash.h"

void np_state_lane_init(np_state_lane* lane) {
    if (!lane) return;
    lane->height = 0u;
    lane->tx_count = 0u;
    lane->root_low = 0x9E3779B97F4A7C15ull;
    lane->root_high = 0xD1B54A32D192ED03ull;
}

void np_state_apply_delta(np_state_lane* lane, const np_state_delta* delta) {
    if (!lane || !delta) return;
    const uint64_t mix0 = np_mix64(delta->batch ^ np_mix64(delta->cell) ^ ((uint64_t)delta->lane << 48u));
    const uint64_t mix1 = np_mix64(delta->digest_low ^ np_mix64(delta->digest_high) ^ delta->tx_count);
    lane->height += 1u;
    lane->tx_count += delta->tx_count;
    lane->root_low = np_mix64(lane->root_low ^ mix0 ^ lane->height);
    lane->root_high = np_mix64(lane->root_high ^ mix1 ^ lane->tx_count);
}

void np_state_checkpoint_build(const np_state_lane* lanes, uint32_t lane_count, uint64_t checkpoint, np_state_checkpoint* out) {
    if (!out) return;
    out->checkpoint = checkpoint;
    out->global_low = np_mix64(0xA5A5A5A5A5A5A5A5ull ^ checkpoint);
    out->global_high = np_mix64(0x5A5A5A5A5A5A5A5Aull ^ checkpoint);
    out->total_tx = 0u;
    out->max_height = 0u;
    if (!lanes) return;
    for (uint32_t i = 0; i < lane_count; ++i) {
        out->global_low = np_mix64(out->global_low ^ lanes[i].root_low ^ ((uint64_t)i << 32u));
        out->global_high = np_mix64(out->global_high ^ lanes[i].root_high ^ lanes[i].height);
        out->total_tx += lanes[i].tx_count;
        if (lanes[i].height > out->max_height) out->max_height = lanes[i].height;
    }
}

int np_state_checkpoint_equal(const np_state_checkpoint* a, const np_state_checkpoint* b) {
    if (!a || !b) return 0;
    return a->checkpoint == b->checkpoint && a->global_low == b->global_low && a->global_high == b->global_high && a->total_tx == b->total_tx && a->max_height == b->max_height;
}
