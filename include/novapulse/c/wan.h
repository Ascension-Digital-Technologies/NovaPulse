#ifndef NOVAPULSE_C_WAN_H
#define NOVAPULSE_C_WAN_H

#include "novapulse/c/abi.h"
#include "novapulse/c/crypto.h"

#ifdef __cplusplus
extern "C" {
#endif

/* WAN peer-quality primitive for bootstrap identity, address advertisement, and routing decisions. */
typedef enum np_wan_quality {
    NP_WAN_QUALITY_EXCELLENT = 0,
    NP_WAN_QUALITY_GOOD = 1,
    NP_WAN_QUALITY_FAIR = 2,
    NP_WAN_QUALITY_BAD = 3,
    NP_WAN_QUALITY_QUARANTINED = 4
} np_wan_quality;

typedef struct np_wan_peer_state {
    uint16_t validator_id;
    uint16_t advertised_port;
    uint32_t advertised_ip_be;
    uint64_t session_nonce;
    uint64_t identity_digest;
    uint64_t last_rtt_us;
    uint64_t ewma_rtt_us;
    uint64_t last_seen_ns;
    uint64_t quarantined_until_ns;
    int32_t score;
    uint8_t quality;
    uint8_t reserved[3];
} np_wan_peer_state;

void np_wan_peer_init(np_wan_peer_state* peer, uint16_t validator_id, uint32_t advertised_ip_be, uint16_t advertised_port, uint64_t session_nonce);
uint64_t np_wan_identity_digest(uint64_t network, uint64_t epoch, uint16_t validator_id, uint32_t advertised_ip_be, uint16_t advertised_port, const np_public_key* public_key, uint64_t session_nonce);
uint8_t np_wan_quality_from_latency(uint64_t ewma_rtt_us, int32_t score);
void np_wan_peer_observe(np_wan_peer_state* peer, uint64_t now_ns, uint64_t rtt_us, int32_t score_delta);
int np_wan_peer_should_quarantine(const np_wan_peer_state* peer, uint64_t now_ns, int32_t min_score, uint64_t max_ewma_rtt_us);
void np_wan_peer_quarantine(np_wan_peer_state* peer, uint64_t now_ns, uint64_t quarantine_ms);
int32_t np_wan_route_score(const np_wan_peer_state* peer, uint64_t now_ns);
const char* np_wan_quality_name(uint8_t quality);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_WAN_H */
