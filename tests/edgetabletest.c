#include "novapulse/c/edge.h"
#include <stdio.h>

int main(void) {
    np_edge_policy p;
    np_edge_policy_default(&p);
    p.enabled = 1u;
    p.quarantine_score = -100;
    p.penalty_quarantine_score = -80;
    p.quarantine_ns = 1000u;

    np_edge_table table;
    np_edge_table_init(&table, &p);

    np_edge_sample good = {20u,0u,0u,0u,0u,0u,0u};
    np_edge_decision a = np_edge_table_observe(&table, &p, 101u, &good, 10u);
    if (a.action != NP_EDGE_ACTION_ALLOW) return 1;
    if (table.peer_count != 1u) return 2;

    np_edge_sample bad = {0u,8u,2u,4u,3u,2u,0u};
    np_edge_decision b = np_edge_table_observe(&table, &p, 202u, &bad, 20u);
    if (b.action != NP_EDGE_ACTION_QUARANTINE) return 3;
    if (table.peer_count != 2u) return 4;
    if (np_edge_table_quarantined_count(&table, 30u) != 1u) return 5;
    if (np_edge_table_worst_score(&table) >= 0) return 6;

    if (!np_edge_table_load_quarantine(&table, &p, 303u, -250, 5000u, 10u, 1u, 40u)) return 7;
    if (np_edge_table_quarantined_count(&table, 50u) != 2u) return 8;

    np_edge_peer_state* peer = np_edge_table_find(&table, 303u);
    if (!peer) return 9;
    if (np_edge_route_weight(peer, 50u, 8u) != 0u) return 10;
    if (np_edge_route_weight(peer, 6000u, 8u) == 0u) return 11;
    if (np_edge_table_digest(&table) == 0u) return 12;

    printf("edgetabletest PASS\n");
    return 0;
}
