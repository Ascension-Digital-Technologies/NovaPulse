#ifndef NOVAPULSE_C_SLAB_H
#define NOVAPULSE_C_SLAB_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Fixed byte arena for packet/frame payloads. The caller owns memory. */
typedef struct np_slab {
    uint8_t* bytes;
    uint32_t capacity;
    uint32_t cursor;
    uint32_t overflow;
} np_slab;

int np_slab_init(np_slab* slab, void* memory, uint32_t capacity);
int np_slab_write(np_slab* slab, const void* data, uint32_t size, np_slab_ref* out_ref);
int np_slab_read(const np_slab* slab, np_slab_ref ref, void* out, uint32_t out_capacity);
const uint8_t* np_slab_ptr(const np_slab* slab, np_slab_ref ref);
uint32_t np_slab_used(const np_slab* slab);
uint32_t np_slab_remaining(const np_slab* slab);
void np_slab_reset(np_slab* slab);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_SLAB_H */
