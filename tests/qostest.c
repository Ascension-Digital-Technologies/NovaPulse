#include "novapulse/c/qos.h"
#include "novapulse/c/frame.h"
#include <stdio.h>

int main(void) {
    np_qos_policy p;
    np_qos_policy_default(&p);
    p.enabled = 1u;
    p.max_tokens = 8u;
    p.refill_per_tick = 1u;
    p.congestion_low = 2u;
    p.congestion_high = 4u;
    p.low_priority_drop_score = -10;
    p.min_reserved_cert_tokens = 1u;

    np_qos_class_state states[NP_QOS_CLASS_COUNT];
    for (uint32_t i = 0u; i < NP_QOS_CLASS_COUNT; ++i) np_qos_state_init(&states[i], i, &p);

    if (np_qos_class_for_frame(NP_FRAME_CERT) != NP_QOS_CLASS_CERT) return 1;
    if (np_qos_class_for_frame(NP_FRAME_CELL_LOCK) != NP_QOS_CLASS_CONSENSUS) return 2;
    if (np_qos_class_for_frame(NP_FRAME_DATA_REQUEST) != NP_QOS_CLASS_REPAIR) return 3;
    if (np_qos_class_for_frame(NP_FRAME_FINAL_RECEIPT) != NP_QOS_CLASS_RECEIPT) return 4;
    if (np_qos_class_for_frame(NP_FRAME_TX_BATCH) != NP_QOS_CLASS_TX) return 5;

    np_qos_decision cert = np_qos_admit(states, NP_QOS_CLASS_COUNT, &p, NP_FRAME_CERT, -1000, 9u, 128u, 1u);
    if (!cert.allowed) return 6;
    np_qos_decision tx = np_qos_admit(states, NP_QOS_CLASS_COUNT, &p, NP_FRAME_TX_BATCH, -1000, 9u, 128u, 2u);
    if (tx.allowed || tx.drop_reason != 1u) return 7;

    for (uint32_t i = 0u; i < 16u; ++i) {
        (void)np_qos_admit(states, NP_QOS_CLASS_COUNT, &p, NP_FRAME_TX_BATCH, 0, 0u, 4096u, 100u + i);
    }
    if (states[NP_QOS_CLASS_TX].dropped == 0u) return 8;
    np_qos_tick(states, NP_QOS_CLASS_COUNT, &p);
    if (np_qos_policy_digest(&p) == 0u) return 9;
    printf("qostest PASS\n");
    return 0;
}
