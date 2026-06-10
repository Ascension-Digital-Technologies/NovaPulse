#include "novapulse/c/egress.h"
#include "novapulse/c/hash.h"

void np_egress_policy_default(np_egress_policy* out) {
    if (!out) return;
    out->enabled = 0u;
    out->max_group_packets = 32u;
    out->peer_packet_budget = 256u;
    out->peer_byte_budget = 1024u * 1024u;
    out->throttle_score = -500;
    out->fairness_quantum = 8u;
}

void np_egress_peer_init(np_egress_peer_state* peer, uint32_t peer_id, int32_t score) {
    if (!peer) return;
    peer->peer_id = peer_id;
    peer->score = score;
    peer->queued_packets = 0u;
    peer->queued_bytes = 0u;
    peer->deficit = 0u;
    peer->enqueued_packets = 0u;
    peer->sent_packets = 0u;
    peer->dropped_packets = 0u;
    peer->throttled_packets = 0u;
    peer->last_ns = 0u;
    peer->digest = np_mix64(((uint64_t)peer_id << 32u) ^ (uint32_t)score ^ UINT64_C(0xE6E7E55A51C0FFEE));
}

uint32_t np_egress_clamp_group(uint32_t requested) {
    if (requested == 0u) return 1u;
    if (requested > NP_EGRESS_MAX_SEND_GROUP) return NP_EGRESS_MAX_SEND_GROUP;
    return requested;
}

int np_egress_peer_should_throttle(const np_egress_peer_state* peer, const np_egress_policy* policy) {
    if (!peer || !policy) return 0;
    if (!policy->enabled) return 0;
    return peer->score <= policy->throttle_score;
}

int np_egress_enqueue(np_egress_peer_state* peer, const np_egress_policy* policy, uint32_t bytes, uint64_t now_ns) {
    if (!peer || !policy) return 0;
    if (np_egress_peer_should_throttle(peer, policy)) {
        peer->throttled_packets += 1u;
        peer->digest = np_mix64(peer->digest ^ UINT64_C(0xBAD5C0DE) ^ now_ns);
        return 0;
    }
    if (policy->enabled && policy->peer_packet_budget != 0u && peer->queued_packets >= policy->peer_packet_budget) {
        peer->dropped_packets += 1u;
        peer->digest = np_mix64(peer->digest ^ UINT64_C(0xD90ED90E) ^ bytes ^ now_ns);
        return 0;
    }
    if (policy->enabled && policy->peer_byte_budget != 0u && peer->queued_bytes + bytes > policy->peer_byte_budget) {
        peer->dropped_packets += 1u;
        peer->digest = np_mix64(peer->digest ^ UINT64_C(0xB17ED20F) ^ bytes ^ now_ns);
        return 0;
    }
    peer->queued_packets += 1u;
    peer->queued_bytes += bytes;
    peer->enqueued_packets += 1u;
    peer->last_ns = now_ns;
    peer->digest = np_mix64(peer->digest ^ ((uint64_t)bytes << 7u) ^ peer->queued_packets ^ now_ns);
    return 1;
}

uint32_t np_egress_select_peer(np_egress_peer_state* peers, uint32_t peer_count, const np_egress_policy* policy, uint64_t round) {
    if (!peers || peer_count == 0u) return UINT32_MAX;
    if (peer_count > NP_EGRESS_MAX_PEERS) peer_count = NP_EGRESS_MAX_PEERS;
    uint32_t best = UINT32_MAX;
    uint32_t best_credit = 0u;
    const uint32_t quantum = (policy && policy->fairness_quantum != 0u) ? policy->fairness_quantum : 1u;
    for (uint32_t probe = 0u; probe < peer_count; ++probe) {
        const uint32_t i = (uint32_t)((round + probe) % peer_count);
        np_egress_peer_state* p = &peers[i];
        if (p->queued_packets == 0u) continue;
        if (policy && np_egress_peer_should_throttle(p, policy)) continue;
        p->deficit += quantum;
        if (p->deficit >= 1u && (best == UINT32_MAX || p->deficit > best_credit)) {
            best = i;
            best_credit = p->deficit;
        }
    }
    return best;
}

uint32_t np_egress_build_group(np_egress_peer_state* peers, uint32_t peer_count, const np_egress_policy* policy, uint32_t packet_bytes, uint64_t now_ns, np_egress_group_plan* out) {
    if (!out) return 0u;
    out->peer_count = 0u;
    out->packet_count = 0u;
    out->byte_count = 0u;
    out->throttled_count = 0u;
    out->digest = UINT64_C(0x9368E53C2F6AF274);
    if (!peers || peer_count == 0u) return 0u;
    if (peer_count > NP_EGRESS_MAX_PEERS) peer_count = NP_EGRESS_MAX_PEERS;
    np_egress_policy local;
    if (!policy) { np_egress_policy_default(&local); policy = &local; }
    const uint32_t limit = np_egress_clamp_group(policy->max_group_packets);
    for (uint32_t round = 0u; round < peer_count && out->packet_count < limit; ++round) {
        const uint32_t idx = np_egress_select_peer(peers, peer_count, policy, round);
        if (idx == UINT32_MAX) break;
        np_egress_peer_state* p = &peers[idx];
        if (np_egress_peer_should_throttle(p, policy)) { p->throttled_packets += 1u; out->throttled_count += 1u; continue; }
        p->queued_packets -= 1u;
        if (p->queued_bytes >= packet_bytes) p->queued_bytes -= packet_bytes; else p->queued_bytes = 0u;
        if (p->deficit > 0u) p->deficit -= 1u;
        p->sent_packets += 1u;
        p->last_ns = now_ns;
        p->digest = np_mix64(p->digest ^ UINT64_C(0x51A7E5E7) ^ p->sent_packets ^ now_ns);
        out->peer_count += 1u;
        out->packet_count += 1u;
        out->byte_count += packet_bytes;
        out->digest = np_mix64(out->digest ^ p->digest ^ ((uint64_t)p->peer_id << 32u) ^ out->packet_count);
    }
    return out->packet_count;
}

uint64_t np_egress_policy_digest(uint32_t tx_tiles, uint32_t peer_count, const np_egress_policy* policy) {
    np_egress_policy local;
    if (!policy) { np_egress_policy_default(&local); policy = &local; }
    const uint64_t words[8] = {
        tx_tiles,
        peer_count,
        policy->enabled,
        policy->max_group_packets,
        policy->peer_packet_budget,
        policy->peer_byte_budget,
        (uint32_t)policy->throttle_score,
        policy->fairness_quantum
    };
    np_hash256 h = np_hash_words(words, 8u);
    return h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
}
