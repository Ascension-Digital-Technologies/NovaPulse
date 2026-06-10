#ifndef NOVAPULSE_C_ROUTER_H
#define NOVAPULSE_C_ROUTER_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Power-of-two/any-count shard mapper used by parse/pulse routing. */
uint32_t np_route_shard_u64(uint64_t value, uint32_t shard_count);
uint32_t np_route_lane(uint16_t lane, uint32_t shard_count);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_ROUTER_H */
