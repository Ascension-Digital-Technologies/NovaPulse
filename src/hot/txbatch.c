#include "novapulse/c/txbatch.h"
#include "novapulse/c/hash.h"

void np_txbatch_policy_default(np_txbatch_policy* out) {
    if (!out) return;
    out->enabled = 0u;
    out->max_frames = 8u;
    out->max_bytes = 64u * 1024u;
    out->max_delay_ns = 250000ull;
}

uint32_t np_txbatch_clamp_frames(uint32_t requested) {
    if (requested == 0u) return 1u;
    if (requested > NP_TXBATCH_MAX_SOURCE_BATCH) return NP_TXBATCH_MAX_SOURCE_BATCH;
    return requested;
}

void np_txbatch_reset(np_txbatch_state* state, uint32_t source_id, uint64_t now_ns) {
    if (!state) return;
    state->frames = 0u;
    state->bytes = 0u;
    state->source_id = source_id;
    state->first_ns = now_ns;
    state->digest = np_mix64(((uint64_t)source_id << 32u) ^ now_ns ^ UINT64_C(0xD1B54A32D192ED03));
}

int np_txbatch_should_flush(const np_txbatch_state* state, const np_txbatch_policy* policy, uint64_t now_ns) {
    if (!state || !policy) return 0;
    if (!policy->enabled) return state->frames > 0u;
    if (state->frames == 0u) return 0;
    if (state->frames >= np_txbatch_clamp_frames(policy->max_frames)) return 1;
    if (policy->max_bytes != 0u && state->bytes >= policy->max_bytes) return 1;
    if (policy->max_delay_ns != 0u && now_ns >= state->first_ns && now_ns - state->first_ns >= policy->max_delay_ns) return 1;
    return 0;
}

int np_txbatch_add(np_txbatch_state* state, const np_txbatch_policy* policy, uint32_t bytes, uint64_t now_ns) {
    if (!state || !policy) return 0;
    if (state->frames == 0u) state->first_ns = now_ns;
    state->frames += 1u;
    state->bytes += bytes;
    state->digest = np_mix64(state->digest ^ ((uint64_t)bytes << 17u) ^ state->frames ^ now_ns);
    return np_txbatch_should_flush(state, policy, now_ns);
}

uint64_t np_txbatch_plan_digest(uint32_t tx_tiles, uint32_t source_rings, const np_txbatch_policy* policy) {
    np_txbatch_policy local;
    if (!policy) { np_txbatch_policy_default(&local); policy = &local; }
    const uint64_t words[6] = {
        tx_tiles,
        source_rings,
        policy->enabled,
        policy->max_frames,
        policy->max_bytes,
        policy->max_delay_ns
    };
    np_hash256 h = np_hash_words(words, 6u);
    return h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
}
