#include "novapulse/c/ingress.h"
#include "novapulse/c/frame.h"
#include <stdio.h>

int main(void) {
    np_ingress_policy p;
    np_ingress_policy_default(&p);
    p.enabled = 1u;
    p.max_tokens = 4u;
    p.refill_per_tick = 1u;
    p.queue_high = 4u;
    p.malformed_burst = 1u;
    p.low_score_drop = -10;
    p.quarantine_unknown_validators = 1u;
    p.quarantine_ns = 1000u;

    np_ingress_peer_state peer;
    np_ingress_peer_init(&peer, 123u, &p);

    np_ingress_decision ok = np_ingress_admit(&peer, &p, NP_FRAME_TX_BATCH, 0u, 0u, 0u, 0, 0u, 128u, 1u);
    if (!ok.allowed) return 1;

    np_ingress_decision malformed = np_ingress_admit(&peer, &p, 0u, 0u, 0u, 1u, 0, 0u, 128u, 2u);
    if (malformed.allowed || malformed.drop_reason != NP_INGRESS_DROP_MALFORMED_RATE) return 2;

    np_ingress_decision unknown = np_ingress_admit(&peer, &p, NP_FRAME_CELL_LOCK, 1u, 0u, 0u, 0, 0u, 128u, 3u);
    if (unknown.allowed || unknown.drop_reason != NP_INGRESS_DROP_UNKNOWN_VALIDATOR) return 3;

    np_ingress_decision quarantined = np_ingress_admit(&peer, &p, NP_FRAME_TX_BATCH, 0u, 1u, 0u, 0, 0u, 128u, 4u);
    if (quarantined.allowed || quarantined.drop_reason != NP_INGRESS_DROP_QUARANTINED) return 4;

    np_ingress_tick(&peer, 1u, &p, 2000u);
    np_ingress_decision low = np_ingress_admit(&peer, &p, NP_FRAME_TX_BATCH, 0u, 1u, 0u, -100, 8u, 128u, 2001u);
    if (low.allowed || low.drop_reason != NP_INGRESS_DROP_LOW_SCORE) return 5;

    if (np_ingress_queue_pressure(8u, &p) != 2u) return 6;
    if (np_ingress_policy_digest(&p) == 0u) return 7;

    printf("ingresstest PASS\n");
    return 0;
}
