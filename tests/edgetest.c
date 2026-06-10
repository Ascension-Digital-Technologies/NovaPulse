#include "novapulse/c/edge.h"
#include <stdio.h>

int main(void) {
    np_edge_policy p;
    np_edge_policy_default(&p);
    p.enabled = 1u;
    p.quarantine_score = -100;
    p.penalty_quarantine_score = -80;
    p.quarantine_ns = 1000u;
    p.decay_per_tick = 10u;

    np_edge_peer_state peer;
    np_edge_peer_init(&peer, 7u, &p);

    np_edge_sample good = {10u,0u,0u,0u,0u,0u,0u};
    np_edge_decision d0 = np_edge_observe(&peer, &p, &good, 1u);
    if (d0.action != NP_EDGE_ACTION_ALLOW || d0.score <= 0) return 1;

    np_edge_sample bad = {0u,4u,4u,4u,2u,1u,0u};
    np_edge_decision d1 = np_edge_observe(&peer, &p, &bad, 2u);
    if (d1.action != NP_EDGE_ACTION_QUARANTINE) return 2;
    if (d1.quarantined_until_ns == 0u) return 3;

    np_edge_decision d2 = np_edge_observe(&peer, &p, &good, 3u);
    if (d2.action != NP_EDGE_ACTION_QUARANTINE) return 4;

    np_edge_tick(&peer, 1u, &p, 2000u);
    if (peer.quarantined_until_ns != 0u) return 5;
    if (np_edge_policy_digest(&p) == 0u) return 6;
    if (np_edge_peer_digest(&peer) == 0u) return 7;

    printf("edgetest PASS\n");
    return 0;
}
