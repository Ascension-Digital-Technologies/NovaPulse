#include "novapulse/c/peer.h"
#include <stdio.h>

int main(void) {
    np_peer_score peer;
    np_peer_score_init(&peer);
    np_peer_score_good(&peer);
    np_peer_score_good(&peer);
    np_peer_score_bad(&peer);
    np_peer_score_duplicate(&peer);
    np_peer_score_repair(&peer);
    if (peer.good_frames != 2u || peer.bad_frames != 1u || peer.duplicate_frames != 1u || peer.repair_frames != 1u) {
        fprintf(stderr, "peer counters mismatch\n");
        return 1;
    }
    if (!np_peer_score_should_throttle(&peer, 0)) {
        fprintf(stderr, "peer should be throttled below zero score\n");
        return 1;
    }
    uint64_t a = np_peer_session_nonce(1u, 1u, 2u, 12345u);
    uint64_t b = np_peer_session_nonce(1u, 1u, 2u, 12345u);
    uint64_t c = np_peer_session_nonce(1u, 1u, 3u, 12345u);
    if (a == 0u || a != b || a == c) {
        fprintf(stderr, "session nonce derivation failed\n");
        return 1;
    }
    uint64_t r1 = np_peer_frame_replay_key(1u, 1u, 42u, 2u, 4u, 1u, 11u, 12u);
    uint64_t r2 = np_peer_frame_replay_key(1u, 1u, 42u, 2u, 4u, 1u, 11u, 12u);
    uint64_t r3 = np_peer_frame_replay_key(1u, 1u, 42u, 2u, 4u, 1u, 11u, 13u);
    if (r1 == 0u || r1 != r2 || r1 == r3) {
        fprintf(stderr, "replay key derivation failed\n");
        return 1;
    }
    printf("peertest PASS score=%d nonce=%llu replay=%llu\n", peer.score, (unsigned long long)a, (unsigned long long)r1);
    return 0;
}
