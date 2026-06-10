#ifndef NOVAPULSE_C_DISCOVERY_H
#define NOVAPULSE_C_DISCOVERY_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Lightweight C peer-discovery planner used by the hot networking/deployment path. */
typedef struct np_discovery_peer {
    uint32_t ip_be;
    uint16_t port;
    uint16_t validator_id;
    uint64_t last_seen_ns;
    int32_t score;
    uint8_t bootstrap;
    uint8_t active;
    uint8_t reserved[2];
} np_discovery_peer;

typedef struct np_discovery_table {
    np_discovery_peer* peers;
    uint32_t capacity;
    uint32_t count;
} np_discovery_table;

int np_discovery_init(np_discovery_table* table, np_discovery_peer* storage, uint32_t capacity);
int np_discovery_add_or_update(np_discovery_table* table, uint32_t ip_be, uint16_t port, uint16_t validator_id, uint64_t now_ns, int32_t score, int bootstrap);
int np_discovery_mark_inactive(np_discovery_table* table, uint32_t ip_be, uint16_t port);
uint32_t np_discovery_active_count(const np_discovery_table* table);
uint32_t np_discovery_select_bootstrap(const np_discovery_table* table, np_discovery_peer* out, uint32_t out_capacity);
uint32_t np_discovery_select_best(const np_discovery_table* table, np_discovery_peer* out, uint32_t out_capacity);
uint64_t np_discovery_table_digest(const np_discovery_table* table);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_DISCOVERY_H */
