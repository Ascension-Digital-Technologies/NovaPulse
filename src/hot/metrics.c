#include "novapulse/c/metrics.h"

void np_tile_metrics_reset(np_tile_metrics* metrics) {
    if (metrics == 0) {
        return;
    }
    atomic_store_explicit(&metrics->received, 0u, memory_order_relaxed);
    atomic_store_explicit(&metrics->emitted, 0u, memory_order_relaxed);
    atomic_store_explicit(&metrics->dropped, 0u, memory_order_relaxed);
    atomic_store_explicit(&metrics->busy_ticks, 0u, memory_order_relaxed);
    atomic_store_explicit(&metrics->backpressure, 0u, memory_order_relaxed);
}

void np_tile_metrics_add_received(np_tile_metrics* metrics, uint64_t count) {
    if (metrics != 0) atomic_fetch_add_explicit(&metrics->received, count, memory_order_relaxed);
}

void np_tile_metrics_add_emitted(np_tile_metrics* metrics, uint64_t count) {
    if (metrics != 0) atomic_fetch_add_explicit(&metrics->emitted, count, memory_order_relaxed);
}

void np_tile_metrics_add_dropped(np_tile_metrics* metrics, uint64_t count) {
    if (metrics != 0) atomic_fetch_add_explicit(&metrics->dropped, count, memory_order_relaxed);
}

void np_tile_metrics_add_busy(np_tile_metrics* metrics, uint64_t count) {
    if (metrics != 0) atomic_fetch_add_explicit(&metrics->busy_ticks, count, memory_order_relaxed);
}

void np_tile_metrics_add_backpressure(np_tile_metrics* metrics, uint64_t count) {
    if (metrics != 0) atomic_fetch_add_explicit(&metrics->backpressure, count, memory_order_relaxed);
}

np_tile_metrics_snapshot np_tile_metrics_snapshot_read(const np_tile_metrics* metrics) {
    np_tile_metrics_snapshot out = {0u, 0u, 0u, 0u, 0u};
    if (metrics == 0) {
        return out;
    }
    out.received = atomic_load_explicit(&metrics->received, memory_order_relaxed);
    out.emitted = atomic_load_explicit(&metrics->emitted, memory_order_relaxed);
    out.dropped = atomic_load_explicit(&metrics->dropped, memory_order_relaxed);
    out.busy_ticks = atomic_load_explicit(&metrics->busy_ticks, memory_order_relaxed);
    out.backpressure = atomic_load_explicit(&metrics->backpressure, memory_order_relaxed);
    return out;
}
