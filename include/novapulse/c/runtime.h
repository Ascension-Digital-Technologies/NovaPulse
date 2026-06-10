#ifndef NOVAPULSE_C_RUNTIME_H
#define NOVAPULSE_C_RUNTIME_H

#include "novapulse/c/abi.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NP_RUNTIME_MAX_TILES 64u

/* Linux/Firedancer-style runtime layout planner. This is deliberately a C
 * hot-path boundary so the C++ node can request a deterministic plan without
 * embedding policy in the tile loop. */
typedef struct np_runtime_config {
    uint32_t cpu_count;
    uint32_t numa_nodes;
    uint32_t pin_base;
    uint32_t rx_tiles;
    uint32_t tx_tiles;
    uint32_t parse_tiles;
    uint32_t verify_tiles;
    uint32_t lock_tiles;
    uint32_t execute_tiles;
    uint32_t rx_packet_budget;
    uint32_t tx_packet_budget;
    uint32_t batch_size;
    uint32_t reuseport_fanout;
    uint32_t numa_aware;
    uint32_t preferred_numa_node;
    uint32_t kernel_bypass_mode; /* 0=udp, 1=io_uring experiment, 2=af_xdp scaffold */
} np_runtime_config;

typedef struct np_runtime_tile_plan {
    uint32_t tile_count;
    uint32_t cpu[NP_RUNTIME_MAX_TILES];
    uint32_t numa_node[NP_RUNTIME_MAX_TILES];
    uint32_t kind[NP_RUNTIME_MAX_TILES];
    uint32_t budget[NP_RUNTIME_MAX_TILES];
    uint64_t estimated_ring_bytes;
    uint64_t estimated_slab_bytes;
    uint32_t reuseport_sockets;
    uint32_t kernel_bypass_ready;
} np_runtime_tile_plan;

enum {
    NP_RUNTIME_TILE_RX = 1,
    NP_RUNTIME_TILE_TX = 2,
    NP_RUNTIME_TILE_PARSE = 3,
    NP_RUNTIME_TILE_VERIFY = 4,
    NP_RUNTIME_TILE_DATA = 5,
    NP_RUNTIME_TILE_PULSE = 6,
    NP_RUNTIME_TILE_LOCK = 7,
    NP_RUNTIME_TILE_CERT = 8,
    NP_RUNTIME_TILE_FINALITY = 9,
    NP_RUNTIME_TILE_RECOVER = 10,
    NP_RUNTIME_TILE_EXECUTE = 11,
    NP_RUNTIME_TILE_METRICS = 12
};

enum {
    NP_RUNTIME_BYPASS_UDP = 0,
    NP_RUNTIME_BYPASS_IO_URING = 1,
    NP_RUNTIME_BYPASS_AF_XDP = 2
};

void np_runtime_config_default(np_runtime_config* config);
int np_runtime_plan_build(const np_runtime_config* config, np_runtime_tile_plan* plan);
uint64_t np_runtime_plan_digest(const np_runtime_tile_plan* plan);
const char* np_runtime_tile_kind_name(uint32_t kind);
uint32_t np_runtime_recommended_batch(uint32_t mtu_payload_bytes, uint32_t cpu_count);
uint32_t np_runtime_recommended_packet_budget(uint32_t batch_size, uint32_t latency_target_us);
int np_runtime_validate_packet_budget(uint32_t budget);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_RUNTIME_H */
