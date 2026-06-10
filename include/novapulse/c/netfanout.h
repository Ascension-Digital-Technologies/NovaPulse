#ifndef NOVAPULSE_C_NETFANOUT_H
#define NOVAPULSE_C_NETFANOUT_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Network fanout helpers for the hot path.
 *
 * These helpers do not allocate and do not own sockets. They provide stable
 * routing decisions for per-RX and per-TX SPSC ring layouts so multi-tile
 * networking can avoid guarded shared ingress/egress queues.
 */
#define NP_NETFANOUT_MAX_TILES 64u

typedef struct np_netfanout_plan {
    uint32_t rx_tiles;
    uint32_t tx_tiles;
    uint32_t rx_packet_budget;
    uint32_t tx_packet_budget;
    uint64_t ingress_rings;
    uint64_t egress_rings;
    uint64_t ring_bytes_estimate;
    uint64_t digest;
} np_netfanout_plan;

uint32_t np_netfanout_clamp_tiles(uint32_t requested);
uint32_t np_netfanout_pick_rx(uint64_t flow_hash, uint32_t rx_tiles);
uint32_t np_netfanout_pick_tx(uint16_t frame_kind, uint16_t lane, uint64_t digest, uint32_t tx_tiles);
int np_netfanout_plan_build(uint32_t rx_tiles, uint32_t tx_tiles, uint32_t lock_tiles, uint32_t rx_budget, uint32_t tx_budget, np_netfanout_plan* out);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_NETFANOUT_H */
