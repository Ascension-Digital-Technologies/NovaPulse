#include "novapulse/c/runtime.h"
#include <stdio.h>

int main(void) {
    np_runtime_config cfg;
    np_runtime_tile_plan plan;
    np_runtime_config_default(&cfg);
    cfg.cpu_count = 16;
    cfg.numa_nodes = 2;
    cfg.pin_base = 1;
    cfg.rx_tiles = 3;
    cfg.tx_tiles = 2;
    cfg.parse_tiles = 1;
    cfg.verify_tiles = 4;
    cfg.lock_tiles = 2;
    cfg.execute_tiles = 2;
    cfg.reuseport_fanout = 3;
    cfg.rx_packet_budget = 256;
    cfg.tx_packet_budget = 192;
    cfg.batch_size = 32;
    cfg.numa_aware = 1;
    if (!np_runtime_plan_build(&cfg, &plan)) {
        fprintf(stderr, "failed to build split net plan\n");
        return 1;
    }
    unsigned rx = 0, tx = 0;
    for (uint32_t i = 0; i < plan.tile_count; ++i) {
        if (plan.kind[i] == NP_RUNTIME_TILE_RX) ++rx;
        if (plan.kind[i] == NP_RUNTIME_TILE_TX) ++tx;
    }
    if (rx != 3 || tx != 2 || plan.reuseport_sockets != 3) {
        fprintf(stderr, "bad split layout rx=%u tx=%u reuse=%u\n", rx, tx, plan.reuseport_sockets);
        return 2;
    }
    if (np_runtime_plan_digest(&plan) == 0 || plan.estimated_ring_bytes == 0 || plan.estimated_slab_bytes == 0) {
        fprintf(stderr, "bad split layout digest/memory\n");
        return 3;
    }
    printf("nettiletest PASS rx=%u tx=%u reuse=%u tiles=%u\n", rx, tx, plan.reuseport_sockets, plan.tile_count);
    return 0;
}
