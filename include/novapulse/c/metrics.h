#ifndef NOVAPULSE_C_METRICS_H
#define NOVAPULSE_C_METRICS_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Allocation-free tile metric block used by hot tiles and operator console. */
typedef struct np_tile_metrics {
    alignas(NP_CACHELINE) np_atomic_u64 received;
    alignas(NP_CACHELINE) np_atomic_u64 emitted;
    alignas(NP_CACHELINE) np_atomic_u64 dropped;
    alignas(NP_CACHELINE) np_atomic_u64 busy_ticks;
    alignas(NP_CACHELINE) np_atomic_u64 backpressure;
} np_tile_metrics;

typedef struct np_tile_metrics_snapshot {
    uint64_t received;
    uint64_t emitted;
    uint64_t dropped;
    uint64_t busy_ticks;
    uint64_t backpressure;
} np_tile_metrics_snapshot;

void np_tile_metrics_reset(np_tile_metrics* metrics);
void np_tile_metrics_add_received(np_tile_metrics* metrics, uint64_t count);
void np_tile_metrics_add_emitted(np_tile_metrics* metrics, uint64_t count);
void np_tile_metrics_add_dropped(np_tile_metrics* metrics, uint64_t count);
void np_tile_metrics_add_busy(np_tile_metrics* metrics, uint64_t count);
void np_tile_metrics_add_backpressure(np_tile_metrics* metrics, uint64_t count);
np_tile_metrics_snapshot np_tile_metrics_snapshot_read(const np_tile_metrics* metrics);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_METRICS_H */
