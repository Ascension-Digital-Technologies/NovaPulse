#ifndef NOVAPULSE_C_EGRESS_H
#define NOVAPULSE_C_EGRESS_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Peer egress queue and fairness helper.
 *
 * This module is transport-neutral. It gives NetTxTile a deterministic way to
 * account per-peer queued bytes, score-aware throttling, grouped send batches,
 * and weighted fairness without owning sockets or allocating memory.
 */
#define NP_EGRESS_MAX_PEERS 64u
#define NP_EGRESS_MAX_SEND_GROUP 64u

typedef struct np_egress_policy {
    uint32_t enabled;
    uint32_t max_group_packets;
    uint32_t peer_packet_budget;
    uint32_t peer_byte_budget;
    int32_t throttle_score;
    uint32_t fairness_quantum;
} np_egress_policy;

typedef struct np_egress_peer_state {
    uint32_t peer_id;
    int32_t score;
    uint32_t queued_packets;
    uint32_t queued_bytes;
    uint32_t deficit;
    uint64_t enqueued_packets;
    uint64_t sent_packets;
    uint64_t dropped_packets;
    uint64_t throttled_packets;
    uint64_t last_ns;
    uint64_t digest;
} np_egress_peer_state;

typedef struct np_egress_group_plan {
    uint32_t peer_count;
    uint32_t packet_count;
    uint32_t byte_count;
    uint32_t throttled_count;
    uint64_t digest;
} np_egress_group_plan;

void np_egress_policy_default(np_egress_policy* out);
void np_egress_peer_init(np_egress_peer_state* peer, uint32_t peer_id, int32_t score);
uint32_t np_egress_clamp_group(uint32_t requested);
int np_egress_peer_should_throttle(const np_egress_peer_state* peer, const np_egress_policy* policy);
int np_egress_enqueue(np_egress_peer_state* peer, const np_egress_policy* policy, uint32_t bytes, uint64_t now_ns);
uint32_t np_egress_select_peer(np_egress_peer_state* peers, uint32_t peer_count, const np_egress_policy* policy, uint64_t round);
uint32_t np_egress_build_group(np_egress_peer_state* peers, uint32_t peer_count, const np_egress_policy* policy, uint32_t packet_bytes, uint64_t now_ns, np_egress_group_plan* out);
uint64_t np_egress_policy_digest(uint32_t tx_tiles, uint32_t peer_count, const np_egress_policy* policy);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_EGRESS_H */
