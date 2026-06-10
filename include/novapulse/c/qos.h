#ifndef NOVAPULSE_C_QOS_H
#define NOVAPULSE_C_QOS_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Transport QoS helper for the PulseDancer egress path.
 *
 * The module is intentionally socket-free. NetTxTile supplies a frame kind,
 * peer score, queue depth, and packet size. The helper maps the frame into a
 * priority class, applies a small token-bucket/backpressure model, and returns
 * an allow/drop decision plus deterministic counters for metrics/tests.
 */
#define NP_QOS_CLASS_COUNT 5u

enum np_qos_class_id {
    NP_QOS_CLASS_CERT = 0,
    NP_QOS_CLASS_CONSENSUS = 1,
    NP_QOS_CLASS_REPAIR = 2,
    NP_QOS_CLASS_RECEIPT = 3,
    NP_QOS_CLASS_TX = 4
};

typedef struct np_qos_policy {
    uint32_t enabled;
    uint32_t max_tokens;
    uint32_t refill_per_tick;
    uint32_t congestion_low;
    uint32_t congestion_high;
    int32_t low_priority_drop_score;
    uint32_t min_reserved_cert_tokens;
} np_qos_policy;

typedef struct np_qos_class_state {
    uint32_t class_id;
    uint32_t tokens;
    uint32_t weight;
    uint64_t allowed;
    uint64_t dropped;
    uint64_t congested;
    uint64_t digest;
} np_qos_class_state;

typedef struct np_qos_decision {
    uint32_t class_id;
    uint32_t allowed;
    uint32_t drop_reason;
    uint32_t congestion_level;
    uint64_t digest;
} np_qos_decision;

void np_qos_policy_default(np_qos_policy* out);
void np_qos_state_init(np_qos_class_state* state, uint32_t class_id, const np_qos_policy* policy);
void np_qos_tick(np_qos_class_state* states, uint32_t state_count, const np_qos_policy* policy);
uint32_t np_qos_class_for_frame(uint16_t frame_kind);
uint32_t np_qos_congestion_level(uint32_t queued_packets, const np_qos_policy* policy);
np_qos_decision np_qos_admit(np_qos_class_state* states, uint32_t state_count, const np_qos_policy* policy, uint16_t frame_kind, int32_t peer_score, uint32_t queued_packets, uint32_t packet_bytes, uint64_t now_ns);
uint64_t np_qos_policy_digest(const np_qos_policy* policy);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_QOS_H */
