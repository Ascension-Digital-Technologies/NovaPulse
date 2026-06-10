#ifndef NOVAPULSE_C_RING_H
#define NOVAPULSE_C_RING_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Generic single-producer/single-consumer ring.
 *
 * The caller owns slot memory. Capacity must be a power of two. The ring does
 * not allocate, does not log, and uses acquire/release atomics only.
 */
typedef struct np_ring {
    alignas(NP_CACHELINE) np_atomic_u64 head;
    alignas(NP_CACHELINE) np_atomic_u64 tail;
    alignas(NP_CACHELINE) np_atomic_u64 drops;
    uint64_t capacity;
    uint64_t mask;
    uint32_t item_size;
    uint8_t* slots;
} np_ring;

int np_ring_init(np_ring* ring, void* slot_memory, uint64_t capacity, uint32_t item_size);
int np_ring_push(np_ring* ring, const void* item);
int np_ring_pop(np_ring* ring, void* out_item);
uint64_t np_ring_size(const np_ring* ring);
uint64_t np_ring_drops(const np_ring* ring);
void np_ring_reset(np_ring* ring);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_RING_H */
