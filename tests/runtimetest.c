#include "novapulse/c/runtime.h"
#include <stdio.h>

int main(void) {
    np_runtime_config cfg;
    np_runtime_config_default(&cfg);
    cfg.cpu_count = 16;
    cfg.numa_nodes = 2;
    cfg.rx_tiles = 2;
    cfg.tx_tiles = 2;
    cfg.verify_tiles = 4;
    cfg.lock_tiles = 2;
    cfg.execute_tiles = 2;
    cfg.numa_aware = 1;
    cfg.batch_size = np_runtime_recommended_batch(256, cfg.cpu_count);
    cfg.rx_packet_budget = np_runtime_recommended_packet_budget(cfg.batch_size, 1000);
    cfg.tx_packet_budget = cfg.rx_packet_budget;
    cfg.reuseport_fanout = 2;
    np_runtime_tile_plan plan;
    if (!np_runtime_plan_build(&cfg, &plan)) {
        fprintf(stderr, "plan build failed\n");
        return 1;
    }
    if (plan.tile_count < 12 || plan.reuseport_sockets != 2) {
        fprintf(stderr, "bad plan tile_count=%u reuse=%u\n", plan.tile_count, plan.reuseport_sockets);
        return 2;
    }
    uint64_t digest = np_runtime_plan_digest(&plan);
    if (digest == 0) return 3;
    if (!np_runtime_validate_packet_budget(plan.budget[0])) return 4;
    printf("runtimetest PASS tiles=%u digest=%llu\n", plan.tile_count, (unsigned long long)digest);
    return 0;
}
