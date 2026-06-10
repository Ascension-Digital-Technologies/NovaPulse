#include "novapulse/c/discovery.h"
#include <stdio.h>

int main(void) {
    np_discovery_peer storage[8];
    np_discovery_table table;
    if (!np_discovery_init(&table, storage, 8u)) return 1;
    if (!np_discovery_add_or_update(&table, 0x0100007fu, 9000u, 0u, 100u, 10, 1)) return 2;
    if (!np_discovery_add_or_update(&table, 0x0200007fu, 9001u, 1u, 200u, 50, 0)) return 3;
    if (!np_discovery_add_or_update(&table, 0x0300007fu, 9002u, 2u, 300u, -5, 1)) return 4;
    if (np_discovery_active_count(&table) != 3u) return 5;
    np_discovery_peer best[2];
    if (np_discovery_select_best(&table, best, 2u) != 2u) return 6;
    if (best[0].port != 9000u) return 7; /* bootstrap wins before score */
    np_discovery_peer boot[4];
    if (np_discovery_select_bootstrap(&table, boot, 4u) != 2u) return 8;
    if (!np_discovery_mark_inactive(&table, 0x0300007fu, 9002u)) return 9;
    if (np_discovery_active_count(&table) != 2u) return 10;
    const uint64_t digest = np_discovery_table_digest(&table);
    if (digest == 0u) return 11;
    puts("discoverytest PASS");
    return 0;
}
