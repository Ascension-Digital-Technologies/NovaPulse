#ifndef NOVAPULSE_C_ABI_H
#define NOVAPULSE_C_ABI_H

/*
 * NovaPulse C ABI boundary.
 *
 * Hot-path code lives behind this small C surface so packet, ring, slab,
 * frame, and metric primitives can stay cache-friendly, allocation-free, and
 * callable from C++ tile orchestration without virtual dispatch.
 */

#include <stddef.h>
#include <stdint.h>
#if defined(__cplusplus)
#include <atomic>
#else
#include <stdalign.h>
#include <stdatomic.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define NP_CACHELINE 64u
#define NP_FRAME_MAGIC 0x4E56504Cu /* NVPL */
#define NP_FRAME_VERSION 2u

#if defined(__cplusplus)
typedef std::atomic_uint_fast64_t np_atomic_u64;
#else
typedef atomic_uint_fast64_t np_atomic_u64;
#endif

typedef struct np_hash256 {
    uint64_t word[4];
} np_hash256;

typedef struct np_slab_ref {
    uint32_t offset;
    uint32_t size;
    uint64_t hash_low;
    uint64_t hash_high;
} np_slab_ref;

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_ABI_H */
