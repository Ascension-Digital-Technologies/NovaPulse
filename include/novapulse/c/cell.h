#ifndef NOVAPULSE_C_CELL_H
#define NOVAPULSE_C_CELL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum np_cell_namespace {
    NP_CELL_ACCOUNT = 1,
    NP_CELL_OBJECT = 2,
    NP_CELL_MARKET = 3,
    NP_CELL_DOMAIN = 4,
    NP_CELL_STORAGE = 5,
    NP_CELL_VM = 6
};

enum np_cell_access {
    NP_CELL_READ = 1,
    NP_CELL_WRITE = 2
};

typedef struct np_cell_id {
    uint16_t namespace_id;
    uint16_t access;
    uint32_t region;
    uint64_t object;
} np_cell_id;

typedef struct np_cell_stats {
    uint64_t reads;
    uint64_t writes;
    uint64_t conflicts;
    uint64_t hot_score;
} np_cell_stats;

uint64_t np_cell_hash(const np_cell_id* cell);
int np_cell_conflicts(const np_cell_id* a, const np_cell_id* b);
uint64_t np_cell_route_lane(const np_cell_id* cell, uint32_t lanes);
void np_cell_stats_init(np_cell_stats* stats);
void np_cell_stats_observe(np_cell_stats* stats, uint32_t access, int conflict);
int np_cell_is_hot(const np_cell_stats* stats, uint64_t threshold);
uint64_t np_cell_deterministic_winner(uint64_t batch_a, uint64_t digest_a, uint64_t batch_b, uint64_t digest_b, uint64_t entropy);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_CELL_H */
