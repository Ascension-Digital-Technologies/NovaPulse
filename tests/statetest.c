#include "novapulse/c/state.h"
#include <stdio.h>

int main(void) {
    np_state_lane lanes[4];
    for (int i = 0; i < 4; ++i) np_state_lane_init(&lanes[i]);
    np_state_delta d = {0u, 1u, 0u, 100u, 42u, 250u, 0xAAu, 0xBBu};
    np_state_apply_delta(&lanes[0], &d);
    d.lane = 2u; d.batch = 101u; d.cell = 77u; d.tx_count = 3u;
    np_state_apply_delta(&lanes[2], &d);
    np_state_checkpoint c1, c2;
    np_state_checkpoint_build(lanes, 4u, 1u, &c1);
    np_state_checkpoint_build(lanes, 4u, 1u, &c2);
    if (!np_state_checkpoint_equal(&c1, &c2)) { puts("statetest FAIL deterministic"); return 1; }
    if (c1.total_tx != 253u || c1.max_height != 1u) { puts("statetest FAIL totals"); return 2; }
    puts("statetest PASS");
    return 0;
}
