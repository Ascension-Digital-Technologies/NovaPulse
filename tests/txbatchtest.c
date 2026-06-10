#include "novapulse/c/txbatch.h"
#include <stdio.h>
#include <stdint.h>

int main(void) {
    np_txbatch_policy p; np_txbatch_policy_default(&p);
    p.enabled = 1u; p.max_frames = 4u; p.max_bytes = 1000u; p.max_delay_ns = 100u;
    np_txbatch_state s; np_txbatch_reset(&s, 7u, 1000u);
    if (np_txbatch_clamp_frames(999u) != NP_TXBATCH_MAX_SOURCE_BATCH) return 1;
    if (np_txbatch_add(&s, &p, 100u, 1010u)) return 2;
    if (np_txbatch_add(&s, &p, 100u, 1020u)) return 3;
    if (np_txbatch_add(&s, &p, 100u, 1030u)) return 4;
    if (!np_txbatch_add(&s, &p, 100u, 1040u)) return 5;
    np_txbatch_reset(&s, 7u, 2000u);
    if (!np_txbatch_add(&s, &p, 1000u, 2010u)) return 6;
    uint64_t d = np_txbatch_plan_digest(2u, 14u, &p);
    if (d == 0u) return 7;
    printf("txbatchtest PASS digest=%llu\n", (unsigned long long)d);
    return 0;
}
