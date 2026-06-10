#ifndef NOVAPULSE_C_HASH_H
#define NOVAPULSE_C_HASH_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Deterministic simulation mixer. Replace with BLAKE3/SHA-256 for production commitments. */
uint64_t np_mix64(uint64_t value);

/* Hash a fixed sequence of 64-bit words into the simulator Hash256 shape. */
np_hash256 np_hash_words(const uint64_t* words, size_t count);

/* Combine two Hash256 values. */
np_hash256 np_hash_pair(np_hash256 left, np_hash256 right);

/* Hash a byte string without allocation. */
np_hash256 np_hash_bytes(const void* data, size_t size);

/* Constant-time-ish equality for the small simulator hash container. */
int np_hash_equal(np_hash256 left, np_hash256 right);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_HASH_H */
