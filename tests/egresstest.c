#include "novapulse/c/egress.h"
#include <stdio.h>

int main(void) {
    np_egress_policy p;
    np_egress_policy_default(&p);
    p.enabled = 1u;
    p.max_group_packets = 4u;
    p.peer_packet_budget = 8u;
    p.peer_byte_budget = 4096u;
    p.throttle_score = -100;
    p.fairness_quantum = 2u;

    np_egress_peer_state peers[3];
    np_egress_peer_init(&peers[0], 0u, 100);
    np_egress_peer_init(&peers[1], 1u, 50);
    np_egress_peer_init(&peers[2], 2u, -500);

    if (!np_egress_enqueue(&peers[0], &p, 128u, 1000u)) return 1;
    if (!np_egress_enqueue(&peers[1], &p, 128u, 1001u)) return 2;
    if (np_egress_enqueue(&peers[2], &p, 128u, 1002u)) return 3;
    if (peers[2].throttled_packets != 1u) return 4;

    np_egress_group_plan plan;
    if (np_egress_build_group(peers, 3u, &p, 128u, 1100u, &plan) != 2u) return 5;
    if (plan.packet_count != 2u || plan.byte_count != 256u) return 6;
    if (np_egress_clamp_group(999u) != NP_EGRESS_MAX_SEND_GROUP) return 7;
    uint64_t digest = np_egress_policy_digest(2u, 3u, &p);
    if (digest == 0u || plan.digest == 0u) return 8;
    printf("egresstest PASS digest=%llu group=%llu\n", (unsigned long long)digest, (unsigned long long)plan.digest);
    return 0;
}
