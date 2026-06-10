#include "novapulse/c/qos.h"
#include "novapulse/c/frame.h"
#include "novapulse/c/hash.h"

void np_qos_policy_default(np_qos_policy* out) {
    if (!out) return;
    out->enabled = 0u;
    out->max_tokens = 1024u;
    out->refill_per_tick = 64u;
    out->congestion_low = 256u;
    out->congestion_high = 1024u;
    out->low_priority_drop_score = -250;
    out->min_reserved_cert_tokens = 16u;
}

static uint32_t np_qos_weight_for_class(uint32_t class_id) {
    switch (class_id) {
        case NP_QOS_CLASS_CERT: return 8u;
        case NP_QOS_CLASS_CONSENSUS: return 6u;
        case NP_QOS_CLASS_REPAIR: return 4u;
        case NP_QOS_CLASS_RECEIPT: return 3u;
        default: return 1u;
    }
}

void np_qos_state_init(np_qos_class_state* state, uint32_t class_id, const np_qos_policy* policy) {
    if (!state) return;
    np_qos_policy local;
    if (!policy) { np_qos_policy_default(&local); policy = &local; }
    state->class_id = class_id;
    state->tokens = policy->max_tokens;
    state->weight = np_qos_weight_for_class(class_id);
    state->allowed = 0u;
    state->dropped = 0u;
    state->congested = 0u;
    state->digest = np_mix64(UINT64_C(0x9070510A5C1A55E5) ^ class_id ^ ((uint64_t)state->weight << 32u));
}

void np_qos_tick(np_qos_class_state* states, uint32_t state_count, const np_qos_policy* policy) {
    if (!states || state_count == 0u) return;
    np_qos_policy local;
    if (!policy) { np_qos_policy_default(&local); policy = &local; }
    if (state_count > NP_QOS_CLASS_COUNT) state_count = NP_QOS_CLASS_COUNT;
    for (uint32_t i = 0u; i < state_count; ++i) {
        const uint32_t refill = policy->refill_per_tick * (states[i].weight == 0u ? 1u : states[i].weight);
        uint64_t next = (uint64_t)states[i].tokens + refill;
        if (next > policy->max_tokens) next = policy->max_tokens;
        states[i].tokens = (uint32_t)next;
        states[i].digest = np_mix64(states[i].digest ^ UINT64_C(0x71CDEF11) ^ states[i].tokens);
    }
}

uint32_t np_qos_class_for_frame(uint16_t frame_kind) {
    switch (frame_kind) {
        case NP_FRAME_CERT:
        case NP_FRAME_CHECKPOINT_CERT:
        case NP_FRAME_RECOVERY_CERT:
            return NP_QOS_CLASS_CERT;
        case NP_FRAME_PULSE:
        case NP_FRAME_CELL_LOCK:
        case NP_FRAME_CHECKPOINT_FRAME:
        case NP_FRAME_CHECKPOINT_VOTE:
        case NP_FRAME_PEER_HELLO:
        case NP_FRAME_PEER_STATUS:
            return NP_QOS_CLASS_CONSENSUS;
        case NP_FRAME_DATA_REQUEST:
        case NP_FRAME_DATA_SHARD:
        case NP_FRAME_CERT_RANGE_REQUEST:
        case NP_FRAME_CERT_RANGE_RESPONSE:
        case NP_FRAME_MISSING_CERT_REQUEST:
        case NP_FRAME_MISSING_CERT_RESPONSE:
        case NP_FRAME_RECOVERY:
        case NP_FRAME_RECOVERY_VOTE:
            return NP_QOS_CLASS_REPAIR;
        case NP_FRAME_FINAL_RECEIPT:
        case NP_FRAME_RECOVERY_FINAL_RECEIPT:
            return NP_QOS_CLASS_RECEIPT;
        default:
            return NP_QOS_CLASS_TX;
    }
}

uint32_t np_qos_congestion_level(uint32_t queued_packets, const np_qos_policy* policy) {
    np_qos_policy local;
    if (!policy) { np_qos_policy_default(&local); policy = &local; }
    if (queued_packets >= policy->congestion_high) return 2u;
    if (queued_packets >= policy->congestion_low) return 1u;
    return 0u;
}

np_qos_decision np_qos_admit(np_qos_class_state* states, uint32_t state_count, const np_qos_policy* policy, uint16_t frame_kind, int32_t peer_score, uint32_t queued_packets, uint32_t packet_bytes, uint64_t now_ns) {
    np_qos_decision d;
    d.class_id = np_qos_class_for_frame(frame_kind);
    d.allowed = 1u;
    d.drop_reason = 0u;
    d.congestion_level = np_qos_congestion_level(queued_packets, policy);
    d.digest = np_mix64(UINT64_C(0x510A510A510A510A) ^ frame_kind ^ ((uint64_t)d.class_id << 32u) ^ now_ns);
    if (!states || state_count == 0u) return d;
    if (state_count > NP_QOS_CLASS_COUNT) state_count = NP_QOS_CLASS_COUNT;
    np_qos_policy local;
    if (!policy) { np_qos_policy_default(&local); policy = &local; }
    if (!policy->enabled) return d;
    np_qos_class_state* s = NULL;
    for (uint32_t i = 0u; i < state_count; ++i) {
        if (states[i].class_id == d.class_id) { s = &states[i]; break; }
    }
    if (!s) return d;
    const uint32_t cost = 1u + (packet_bytes / 1200u);
    const int low_priority = (d.class_id == NP_QOS_CLASS_TX || d.class_id == NP_QOS_CLASS_RECEIPT);
    if (d.congestion_level == 2u && low_priority && peer_score <= policy->low_priority_drop_score) {
        d.allowed = 0u;
        d.drop_reason = 1u;
    } else if (d.class_id != NP_QOS_CLASS_CERT && s->tokens < cost) {
        d.allowed = 0u;
        d.drop_reason = 2u;
    } else if (d.class_id == NP_QOS_CLASS_CERT && s->tokens < policy->min_reserved_cert_tokens) {
        /* Certs are only dropped when the reserved cert lane is exhausted. */
        d.allowed = 0u;
        d.drop_reason = 3u;
    }
    if (d.allowed) {
        if (s->tokens > cost) s->tokens -= cost; else s->tokens = 0u;
        s->allowed += 1u;
    } else {
        s->dropped += 1u;
    }
    if (d.congestion_level != 0u) s->congested += 1u;
    s->digest = np_mix64(s->digest ^ d.digest ^ ((uint64_t)s->tokens << 32u) ^ s->allowed ^ (s->dropped << 1u));
    d.digest = np_mix64(d.digest ^ s->digest ^ d.allowed ^ ((uint64_t)d.drop_reason << 8u));
    return d;
}

uint64_t np_qos_policy_digest(const np_qos_policy* policy) {
    np_qos_policy local;
    if (!policy) { np_qos_policy_default(&local); policy = &local; }
    const uint64_t words[7] = {
        policy->enabled,
        policy->max_tokens,
        policy->refill_per_tick,
        policy->congestion_low,
        policy->congestion_high,
        (uint32_t)policy->low_priority_drop_score,
        policy->min_reserved_cert_tokens
    };
    np_hash256 h = np_hash_words(words, 7u);
    return h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
}
