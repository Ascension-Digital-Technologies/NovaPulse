#include "novapulse/c/cell.h"
#include <stdio.h>

int main(void) {
    np_cell_id a = {NP_CELL_ACCOUNT, NP_CELL_WRITE, 7u, 42u};
    np_cell_id b = {NP_CELL_ACCOUNT, NP_CELL_READ, 7u, 42u};
    np_cell_id c = {NP_CELL_ACCOUNT, NP_CELL_WRITE, 7u, 43u};
    np_cell_stats stats;
    np_cell_stats_init(&stats);
    if (!np_cell_conflicts(&a, &b)) { puts("celltest FAIL conflict"); return 1; }
    if (np_cell_conflicts(&a, &c)) { puts("celltest FAIL independent"); return 2; }
    for (int i = 0; i < 4; ++i) np_cell_stats_observe(&stats, NP_CELL_WRITE, 1);
    if (!np_cell_is_hot(&stats, 16u)) { puts("celltest FAIL hot"); return 3; }
    if (np_cell_route_lane(&a, 6u) >= 6u) { puts("celltest FAIL route"); return 4; }
    const uint64_t winner = np_cell_deterministic_winner(10u, np_cell_hash(&a), 11u, np_cell_hash(&c), 99u);
    if (winner != 10u && winner != 11u) { puts("celltest FAIL winner"); return 5; }
    puts("celltest PASS");
    return 0;
}
