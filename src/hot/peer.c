#include "novapulse/c/peer.h"
#include "novapulse/c/hash.h"

void np_peer_score_init(np_peer_score* peer) {
    if (peer == 0) return;
    peer->good_frames = 0u;
    peer->bad_frames = 0u;
    peer->duplicate_frames = 0u;
    peer->repair_frames = 0u;
    peer->score = 0;
}

static void clamp_score(np_peer_score* peer) {
    if (peer->score > 1000000) peer->score = 1000000;
    if (peer->score < -1000000) peer->score = -1000000;
}

void np_peer_score_good(np_peer_score* peer) {
    if (peer == 0) return;
    peer->good_frames++;
    peer->score += 2;
    clamp_score(peer);
}

void np_peer_score_bad(np_peer_score* peer) {
    if (peer == 0) return;
    peer->bad_frames++;
    peer->score -= 25;
    clamp_score(peer);
}

void np_peer_score_duplicate(np_peer_score* peer) {
    if (peer == 0) return;
    peer->duplicate_frames++;
    peer->score -= 3;
    clamp_score(peer);
}

void np_peer_score_repair(np_peer_score* peer) {
    if (peer == 0) return;
    peer->repair_frames++;
    peer->score += 1;
    clamp_score(peer);
}

int np_peer_score_should_throttle(const np_peer_score* peer, int32_t threshold) {
    if (peer == 0) return 0;
    return peer->score < threshold;
}

uint64_t np_peer_session_nonce(uint64_t network, uint64_t epoch, uint16_t validator_id, uint64_t boot_ns) {
    uint64_t words[4];
    words[0] = network;
    words[1] = epoch;
    words[2] = ((uint64_t)validator_id << 48u) ^ 0x4E5053455353494FULL; /* NPSESSIO */
    words[3] = boot_ns;
    return np_hash_words(words, 4u).word[0];
}

uint64_t np_peer_frame_replay_key(uint64_t network, uint64_t epoch, uint64_t pulse, uint16_t lane, uint16_t kind, uint16_t signer, uint64_t digest_low, uint64_t digest_high) {
    uint64_t words[5];
    words[0] = network ^ (epoch << 1u);
    words[1] = pulse ^ ((uint64_t)lane << 48u) ^ ((uint64_t)kind << 32u) ^ signer;
    words[2] = digest_low;
    words[3] = digest_high;
    words[4] = 0x4E505245504C4159ULL; /* NPREPLAY */
    return np_hash_words(words, 5u).word[0];
}
