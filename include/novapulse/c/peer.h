#ifndef NOVAPULSE_C_PEER_H
#define NOVAPULSE_C_PEER_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Small C peer-health primitive for the hot networking path. */
typedef struct np_peer_score {
    uint64_t good_frames;
    uint64_t bad_frames;
    uint64_t duplicate_frames;
    uint64_t repair_frames;
    int32_t score;
} np_peer_score;

void np_peer_score_init(np_peer_score* peer);
void np_peer_score_good(np_peer_score* peer);
void np_peer_score_bad(np_peer_score* peer);
void np_peer_score_duplicate(np_peer_score* peer);
void np_peer_score_repair(np_peer_score* peer);
int np_peer_score_should_throttle(const np_peer_score* peer, int32_t threshold);
uint64_t np_peer_session_nonce(uint64_t network, uint64_t epoch, uint16_t validator_id, uint64_t boot_ns);
uint64_t np_peer_frame_replay_key(uint64_t network, uint64_t epoch, uint64_t pulse, uint16_t lane, uint16_t kind, uint16_t signer, uint64_t digest_low, uint64_t digest_high);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_PEER_H */
