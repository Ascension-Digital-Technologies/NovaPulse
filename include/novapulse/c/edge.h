#ifndef NOVAPULSE_C_EDGE_H
#define NOVAPULSE_C_EDGE_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Integrated network-edge abuse guard.
 *
 * This module intentionally stays transport-agnostic. The node feeds it deltas
 * from RX ingress protection, TX egress throttling, QoS drops, malformed-frame
 * pressure, and peer scoring. The helper produces a single per-peer penalty /
 * quarantine decision plus a deterministic digest for operator metrics and WAL
 * replay checks.
 */
#define NP_EDGE_MAX_PEERS 256u

enum np_edge_action {
    NP_EDGE_ACTION_ALLOW = 0,
    NP_EDGE_ACTION_PENALIZE = 1,
    NP_EDGE_ACTION_QUARANTINE = 2
};

typedef struct np_edge_policy {
    uint32_t enabled;
    int32_t quarantine_score;
    int32_t penalty_quarantine_score;
    uint32_t ingress_drop_weight;
    uint32_t egress_drop_weight;
    uint32_t qos_drop_weight;
    uint32_t malformed_weight;
    uint32_t unknown_weight;
    uint32_t recovery_weight;
    uint32_t good_frame_credit;
    uint32_t decay_per_tick;
    uint64_t quarantine_ns;
} np_edge_policy;

typedef struct np_edge_peer_state {
    uint32_t peer_key;
    int32_t score;
    uint64_t events;
    uint64_t penalties;
    uint64_t quarantines;
    uint64_t quarantined_until_ns;
    uint64_t last_update_ns;
    uint64_t digest;
} np_edge_peer_state;

typedef struct np_edge_sample {
    uint64_t good_frames;
    uint64_t ingress_drops;
    uint64_t egress_drops;
    uint64_t qos_drops;
    uint64_t malformed_frames;
    uint64_t unknown_peer_frames;
    uint64_t recovery_frames;
} np_edge_sample;


/*
 * v4.0 per-peer edge table. The table is intentionally fixed-size so it can
 * live inside a hot-path workspace without heap allocation. It is used for
 * persistent quarantine reload, per-peer abuse reports, and edge-aware routing.
 */
typedef struct np_edge_table {
    np_edge_peer_state peers[NP_EDGE_MAX_PEERS];
    uint32_t peer_count;
    uint64_t reloads;
    uint64_t rejects;
    uint64_t digest;
} np_edge_table;

typedef struct np_edge_decision {
    uint32_t action;
    int32_t score;
    uint64_t penalty;
    uint64_t quarantined_until_ns;
    uint64_t digest;
} np_edge_decision;

void np_edge_policy_default(np_edge_policy* out);
void np_edge_peer_init(np_edge_peer_state* peer, uint32_t peer_key, const np_edge_policy* policy);
np_edge_decision np_edge_observe(np_edge_peer_state* peer, const np_edge_policy* policy, const np_edge_sample* sample, uint64_t now_ns);
void np_edge_tick(np_edge_peer_state* peers, uint32_t peer_count, const np_edge_policy* policy, uint64_t now_ns);
uint64_t np_edge_policy_digest(const np_edge_policy* policy);
uint64_t np_edge_peer_digest(const np_edge_peer_state* peer);

void np_edge_table_init(np_edge_table* table, const np_edge_policy* policy);
np_edge_peer_state* np_edge_table_find(np_edge_table* table, uint32_t peer_key);
np_edge_peer_state* np_edge_table_get(np_edge_table* table, uint32_t peer_key, const np_edge_policy* policy);
np_edge_decision np_edge_table_observe(np_edge_table* table, const np_edge_policy* policy, uint32_t peer_key, const np_edge_sample* sample, uint64_t now_ns);
uint32_t np_edge_table_load_quarantine(np_edge_table* table, const np_edge_policy* policy, uint32_t peer_key, int32_t score, uint64_t quarantined_until_ns, uint64_t penalties, uint64_t quarantines, uint64_t now_ns);
uint32_t np_edge_table_quarantined_count(const np_edge_table* table, uint64_t now_ns);
int32_t np_edge_table_worst_score(const np_edge_table* table);
uint64_t np_edge_table_digest(const np_edge_table* table);
uint32_t np_edge_route_weight(const np_edge_peer_state* peer, uint64_t now_ns, uint32_t base_weight);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_EDGE_H */
