#ifndef NOVAPULSE_C_INGRESS_H
#define NOVAPULSE_C_INGRESS_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * RX-side admission and per-peer ingress pressure helper.
 *
 * The module is socket-free and parser-light: NetRxTile supplies the cheap
 * header classification result, peer identity status, peer score, queue depth,
 * and packet size. The helper returns an allow/drop decision before a packet is
 * pushed toward ParseTile/VerifyTile. This keeps malformed or unknown-peer
 * floods from consuming consensus verification capacity.
 */
#define NP_INGRESS_MAX_PEERS 256u

enum np_ingress_drop_reason {
    NP_INGRESS_DROP_NONE = 0,
    NP_INGRESS_DROP_MALFORMED_RATE = 1,
    NP_INGRESS_DROP_UNKNOWN_VALIDATOR = 2,
    NP_INGRESS_DROP_LOW_SCORE = 3,
    NP_INGRESS_DROP_QUEUE_PRESSURE = 4,
    NP_INGRESS_DROP_TOKEN_EMPTY = 5,
    NP_INGRESS_DROP_QUARANTINED = 6
};

typedef struct np_ingress_policy {
    uint32_t enabled;
    uint32_t max_tokens;
    uint32_t refill_per_tick;
    uint32_t queue_high;
    uint32_t malformed_burst;
    int32_t low_score_drop;
    uint32_t quarantine_unknown_validators;
    uint64_t quarantine_ns;
} np_ingress_policy;

typedef struct np_ingress_peer_state {
    uint32_t peer_key;
    uint32_t tokens;
    uint32_t malformed_tokens;
    uint64_t allowed;
    uint64_t dropped;
    uint64_t malformed;
    uint64_t unknown_validator;
    uint64_t quarantined_until_ns;
    uint64_t last_seen_ns;
    int32_t score;
    uint64_t digest;
} np_ingress_peer_state;

typedef struct np_ingress_decision {
    uint32_t allowed;
    uint32_t drop_reason;
    uint32_t queue_pressure;
    uint32_t peer_known;
    uint64_t digest;
} np_ingress_decision;

void np_ingress_policy_default(np_ingress_policy* out);
void np_ingress_peer_init(np_ingress_peer_state* peer, uint32_t peer_key, const np_ingress_policy* policy);
void np_ingress_tick(np_ingress_peer_state* peers, uint32_t peer_count, const np_ingress_policy* policy, uint64_t now_ns);
np_ingress_decision np_ingress_admit(np_ingress_peer_state* peer, const np_ingress_policy* policy, uint16_t frame_kind, uint32_t is_validator_frame, uint32_t peer_known, uint32_t malformed, int32_t peer_score, uint32_t queued_packets, uint32_t packet_bytes, uint64_t now_ns);
uint32_t np_ingress_queue_pressure(uint32_t queued_packets, const np_ingress_policy* policy);
uint64_t np_ingress_policy_digest(const np_ingress_policy* policy);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_INGRESS_H */
