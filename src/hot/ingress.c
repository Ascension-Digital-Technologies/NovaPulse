#include "novapulse/c/ingress.h"
#include "novapulse/c/hash.h"

void np_ingress_policy_default(np_ingress_policy* out) {
    if (!out) return;
    out->enabled = 0u;
    out->max_tokens = 2048u;
    out->refill_per_tick = 128u;
    out->queue_high = 4096u;
    out->malformed_burst = 32u;
    out->low_score_drop = -300;
    out->quarantine_unknown_validators = 0u;
    out->quarantine_ns = UINT64_C(30000000000); /* 30 seconds */
}

void np_ingress_peer_init(np_ingress_peer_state* peer, uint32_t peer_key, const np_ingress_policy* policy) {
    if (!peer) return;
    np_ingress_policy local;
    if (!policy) { np_ingress_policy_default(&local); policy = &local; }
    peer->peer_key = peer_key;
    peer->tokens = policy->max_tokens;
    peer->malformed_tokens = policy->malformed_burst;
    peer->allowed = 0u;
    peer->dropped = 0u;
    peer->malformed = 0u;
    peer->unknown_validator = 0u;
    peer->quarantined_until_ns = 0u;
    peer->last_seen_ns = 0u;
    peer->score = 0;
    peer->digest = np_mix64(UINT64_C(0x1E38E55A1E38E55A) ^ peer_key ^ ((uint64_t)policy->max_tokens << 32u));
}

void np_ingress_tick(np_ingress_peer_state* peers, uint32_t peer_count, const np_ingress_policy* policy, uint64_t now_ns) {
    if (!peers || peer_count == 0u) return;
    np_ingress_policy local;
    if (!policy) { np_ingress_policy_default(&local); policy = &local; }
    for (uint32_t i = 0u; i < peer_count; ++i) {
        uint64_t next = (uint64_t)peers[i].tokens + policy->refill_per_tick;
        if (next > policy->max_tokens) next = policy->max_tokens;
        peers[i].tokens = (uint32_t)next;
        uint64_t mnext = (uint64_t)peers[i].malformed_tokens + 1u;
        if (mnext > policy->malformed_burst) mnext = policy->malformed_burst;
        peers[i].malformed_tokens = (uint32_t)mnext;
        if (peers[i].quarantined_until_ns != 0u && peers[i].quarantined_until_ns <= now_ns) peers[i].quarantined_until_ns = 0u;
        peers[i].digest = np_mix64(peers[i].digest ^ peers[i].tokens ^ ((uint64_t)peers[i].malformed_tokens << 32u) ^ now_ns);
    }
}

uint32_t np_ingress_queue_pressure(uint32_t queued_packets, const np_ingress_policy* policy) {
    np_ingress_policy local;
    if (!policy) { np_ingress_policy_default(&local); policy = &local; }
    if (policy->queue_high == 0u) return 0u;
    if (queued_packets >= policy->queue_high) return 2u;
    if (queued_packets >= (policy->queue_high / 2u)) return 1u;
    return 0u;
}

np_ingress_decision np_ingress_admit(np_ingress_peer_state* peer, const np_ingress_policy* policy, uint16_t frame_kind, uint32_t is_validator_frame, uint32_t peer_known, uint32_t malformed, int32_t peer_score, uint32_t queued_packets, uint32_t packet_bytes, uint64_t now_ns) {
    np_ingress_decision d;
    d.allowed = 1u;
    d.drop_reason = NP_INGRESS_DROP_NONE;
    d.queue_pressure = np_ingress_queue_pressure(queued_packets, policy);
    d.peer_known = peer_known ? 1u : 0u;
    d.digest = np_mix64(UINT64_C(0x1A9E55C001DEC0DE) ^ frame_kind ^ ((uint64_t)packet_bytes << 16u) ^ now_ns);
    np_ingress_policy local;
    if (!policy) { np_ingress_policy_default(&local); policy = &local; }
    if (!peer || !policy->enabled) return d;

    peer->last_seen_ns = now_ns;
    peer->score = peer_score;

    if (peer->quarantined_until_ns != 0u && peer->quarantined_until_ns > now_ns) {
        d.allowed = 0u;
        d.drop_reason = NP_INGRESS_DROP_QUARANTINED;
    } else if (malformed) {
        peer->malformed += 1u;
        if (peer->malformed_tokens == 0u) {
            d.allowed = 0u;
            d.drop_reason = NP_INGRESS_DROP_MALFORMED_RATE;
        } else {
            peer->malformed_tokens -= 1u;
            d.allowed = 0u;
            d.drop_reason = NP_INGRESS_DROP_MALFORMED_RATE;
        }
    } else if (is_validator_frame && !peer_known && policy->quarantine_unknown_validators) {
        peer->unknown_validator += 1u;
        peer->quarantined_until_ns = now_ns + policy->quarantine_ns;
        d.allowed = 0u;
        d.drop_reason = NP_INGRESS_DROP_UNKNOWN_VALIDATOR;
    } else if (peer_score <= policy->low_score_drop && d.queue_pressure != 0u) {
        d.allowed = 0u;
        d.drop_reason = NP_INGRESS_DROP_LOW_SCORE;
    } else if (d.queue_pressure == 2u && !is_validator_frame) {
        d.allowed = 0u;
        d.drop_reason = NP_INGRESS_DROP_QUEUE_PRESSURE;
    } else {
        const uint32_t cost = 1u + (packet_bytes / 1200u);
        if (peer->tokens < cost) {
            d.allowed = 0u;
            d.drop_reason = NP_INGRESS_DROP_TOKEN_EMPTY;
        } else {
            peer->tokens -= cost;
        }
    }

    if (d.allowed) {
        peer->allowed += 1u;
        if (peer->score < 1000) peer->score += 1;
    } else {
        peer->dropped += 1u;
        if (d.drop_reason == NP_INGRESS_DROP_MALFORMED_RATE && peer->score > -1000) peer->score -= 20;
        else if (d.drop_reason == NP_INGRESS_DROP_UNKNOWN_VALIDATOR && peer->score > -1000) peer->score -= 50;
        else if (peer->score > -1000) peer->score -= 5;
    }
    d.digest = np_mix64(d.digest ^ peer->digest ^ d.allowed ^ ((uint64_t)d.drop_reason << 8u) ^ ((uint64_t)peer->tokens << 32u));
    peer->digest = np_mix64(peer->digest ^ d.digest ^ peer->allowed ^ (peer->dropped << 1u) ^ (peer->malformed << 2u));
    return d;
}

uint64_t np_ingress_policy_digest(const np_ingress_policy* policy) {
    np_ingress_policy local;
    if (!policy) { np_ingress_policy_default(&local); policy = &local; }
    const uint64_t words[8] = {
        policy->enabled,
        policy->max_tokens,
        policy->refill_per_tick,
        policy->queue_high,
        policy->malformed_burst,
        (uint32_t)policy->low_score_drop,
        policy->quarantine_unknown_validators,
        policy->quarantine_ns
    };
    np_hash256 h = np_hash_words(words, 8u);
    return h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
}
