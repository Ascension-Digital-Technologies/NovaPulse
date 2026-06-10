#include "novapulse/c/router.h"
#include "novapulse/c/hash.h"

uint32_t np_route_shard_u64(uint64_t value, uint32_t shard_count) {
    if (shard_count == 0u) {
        return 0u;
    }
    return (uint32_t)(np_mix64(value) % (uint64_t)shard_count);
}

uint32_t np_route_lane(uint16_t lane, uint32_t shard_count) {
    if (shard_count == 0u) {
        return 0u;
    }
    return (uint32_t)((uint32_t)lane % shard_count);
}
