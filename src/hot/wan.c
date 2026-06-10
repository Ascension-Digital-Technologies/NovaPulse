#include "novapulse/c/wan.h"
#include "novapulse/c/hash.h"
#include <string.h>

void np_wan_peer_init(np_wan_peer_state* peer, uint16_t validator_id, uint32_t advertised_ip_be, uint16_t advertised_port, uint64_t session_nonce) {
    if (peer == 0) return;
    memset(peer, 0, sizeof(*peer));
    peer->validator_id = validator_id;
    peer->advertised_ip_be = advertised_ip_be;
    peer->advertised_port = advertised_port;
    peer->session_nonce = session_nonce;
    peer->quality = NP_WAN_QUALITY_FAIR;
}

uint64_t np_wan_identity_digest(uint64_t network, uint64_t epoch, uint16_t validator_id, uint32_t advertised_ip_be, uint16_t advertised_port, const np_public_key* public_key, uint64_t session_nonce) {
    uint64_t words[9];
    words[0] = network;
    words[1] = epoch;
    words[2] = ((uint64_t)validator_id << 48u) ^ ((uint64_t)advertised_port << 32u) ^ advertised_ip_be;
    words[3] = session_nonce;
    words[4] = 0x4e5057414e494431ULL; /* NPWANID1 */
    if (public_key != 0) {
        memcpy(&words[5], public_key->bytes, 32u);
    } else {
        words[5] = words[6] = words[7] = words[8] = 0u;
    }
    return np_hash_words(words, 9u).word[0];
}

uint8_t np_wan_quality_from_latency(uint64_t ewma_rtt_us, int32_t score) {
    if (score <= -500) return NP_WAN_QUALITY_QUARANTINED;
    if (score <= -250 || ewma_rtt_us > 1000000u) return NP_WAN_QUALITY_BAD;
    if (ewma_rtt_us <= 50000u && score >= 80) return NP_WAN_QUALITY_EXCELLENT;
    if (ewma_rtt_us <= 150000u && score >= 0) return NP_WAN_QUALITY_GOOD;
    return NP_WAN_QUALITY_FAIR;
}

void np_wan_peer_observe(np_wan_peer_state* peer, uint64_t now_ns, uint64_t rtt_us, int32_t score_delta) {
    if (peer == 0) return;
    peer->last_seen_ns = now_ns;
    peer->last_rtt_us = rtt_us;
    if (peer->ewma_rtt_us == 0u) peer->ewma_rtt_us = rtt_us;
    else peer->ewma_rtt_us = ((peer->ewma_rtt_us * 7u) + rtt_us) / 8u;
    const int64_t next = (int64_t)peer->score + (int64_t)score_delta;
    if (next > 1000) peer->score = 1000;
    else if (next < -1000) peer->score = -1000;
    else peer->score = (int32_t)next;
    peer->quality = np_wan_quality_from_latency(peer->ewma_rtt_us, peer->score);
}

int np_wan_peer_should_quarantine(const np_wan_peer_state* peer, uint64_t now_ns, int32_t min_score, uint64_t max_ewma_rtt_us) {
    if (peer == 0) return 0;
    if (peer->quarantined_until_ns != 0u && now_ns < peer->quarantined_until_ns) return 1;
    if (peer->score <= min_score) return 1;
    if (max_ewma_rtt_us != 0u && peer->ewma_rtt_us > max_ewma_rtt_us) return 1;
    return 0;
}

void np_wan_peer_quarantine(np_wan_peer_state* peer, uint64_t now_ns, uint64_t quarantine_ms) {
    if (peer == 0) return;
    peer->quality = NP_WAN_QUALITY_QUARANTINED;
    peer->quarantined_until_ns = now_ns + quarantine_ms * 1000000u;
}

int32_t np_wan_route_score(const np_wan_peer_state* peer, uint64_t now_ns) {
    if (peer == 0) return -1000000;
    if (peer->quarantined_until_ns != 0u && now_ns < peer->quarantined_until_ns) return -1000000;
    int32_t latency_penalty = (int32_t)(peer->ewma_rtt_us / 1000u);
    if (latency_penalty > 10000) latency_penalty = 10000;
    int32_t quality_bonus = 0;
    if (peer->quality == NP_WAN_QUALITY_EXCELLENT) quality_bonus = 200;
    else if (peer->quality == NP_WAN_QUALITY_GOOD) quality_bonus = 100;
    else if (peer->quality == NP_WAN_QUALITY_BAD) quality_bonus = -250;
    else if (peer->quality == NP_WAN_QUALITY_QUARANTINED) quality_bonus = -1000000;
    return peer->score + quality_bonus - latency_penalty;
}

const char* np_wan_quality_name(uint8_t quality) {
    switch (quality) {
        case NP_WAN_QUALITY_EXCELLENT: return "excellent";
        case NP_WAN_QUALITY_GOOD: return "good";
        case NP_WAN_QUALITY_FAIR: return "fair";
        case NP_WAN_QUALITY_BAD: return "bad";
        case NP_WAN_QUALITY_QUARANTINED: return "quarantined";
        default: return "unknown";
    }
}
