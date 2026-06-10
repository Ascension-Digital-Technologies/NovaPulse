#include "novapulse/c/netfanout.h"
#include <stdio.h>

int main(void) {
    if (np_netfanout_clamp_tiles(0) != 1) return 1;
    if (np_netfanout_pick_rx(123, 1) != 0) return 2;
    if (np_netfanout_pick_tx(3, 2, 999, 1) != 0) return 3;
    for (uint32_t i = 0; i < 1000; ++i) {
        if (np_netfanout_pick_rx(i, 4) >= 4) return 4;
        if (np_netfanout_pick_tx((uint16_t)i, (uint16_t)(i % 6), i * 17u, 4) >= 4) return 5;
    }
    np_netfanout_plan plan;
    if (!np_netfanout_plan_build(2, 3, 4, 256, 128, &plan)) return 6;
    if (plan.ingress_rings != 2 || plan.egress_rings != 27) return 7;
    if (plan.digest == 0) return 8;
    printf("netfanouttest PASS\n");
    return 0;
}
