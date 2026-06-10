#include "novapulse/c/cell.h"
#include "novapulse/c/hash.h"

uint64_t np_cell_hash(const np_cell_id* cell) {
    if (!cell) return 0u;
    uint64_t x = ((uint64_t)cell->namespace_id << 48u) ^ ((uint64_t)cell->access << 40u) ^ ((uint64_t)cell->region << 8u) ^ cell->object;
    return np_mix64(x);
}

int np_cell_conflicts(const np_cell_id* a, const np_cell_id* b) {
    if (!a || !b) return 0;
    if (a->namespace_id != b->namespace_id) return 0;
    if (a->region != b->region) return 0;
    if (a->object != b->object) return 0;
    return ((a->access | b->access) & NP_CELL_WRITE) != 0u;
}

uint64_t np_cell_route_lane(const np_cell_id* cell, uint32_t lanes) {
    if (lanes == 0u) return 0u;
    return np_cell_hash(cell) % lanes;
}

void np_cell_stats_init(np_cell_stats* stats) {
    if (!stats) return;
    stats->reads = 0u;
    stats->writes = 0u;
    stats->conflicts = 0u;
    stats->hot_score = 0u;
}

void np_cell_stats_observe(np_cell_stats* stats, uint32_t access, int conflict) {
    if (!stats) return;
    if ((access & NP_CELL_WRITE) != 0u) stats->writes += 1u; else stats->reads += 1u;
    if (conflict) {
        stats->conflicts += 1u;
        stats->hot_score += 8u;
    } else if (stats->hot_score > 0u) {
        stats->hot_score -= 1u;
    }
    if ((access & NP_CELL_WRITE) != 0u) stats->hot_score += 1u;
}

int np_cell_is_hot(const np_cell_stats* stats, uint64_t threshold) {
    if (!stats) return 0;
    return stats->hot_score >= threshold;
}

uint64_t np_cell_deterministic_winner(uint64_t batch_a, uint64_t digest_a, uint64_t batch_b, uint64_t digest_b, uint64_t entropy) {
    uint64_t score_a = np_mix64(batch_a ^ np_mix64(digest_a) ^ entropy);
    uint64_t score_b = np_mix64(batch_b ^ np_mix64(digest_b) ^ entropy);
    if (score_a == score_b) return batch_a <= batch_b ? batch_a : batch_b;
    return score_a < score_b ? batch_a : batch_b;
}
