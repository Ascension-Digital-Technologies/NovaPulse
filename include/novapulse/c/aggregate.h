#ifndef NOVAPULSE_C_AGGREGATE_H
#define NOVAPULSE_C_AGGREGATE_H

#include "novapulse/c/abi.h"
#include "novapulse/c/crypto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_AGGREGATE_TAG_BYTES 32u

typedef struct np_aggregate_tag {
    uint8_t bytes[NP_AGGREGATE_TAG_BYTES];
} np_aggregate_tag;

/*
 * Builds a compact quorum tag for a certificate payload and signer bitmap.
 *
 * This is intentionally a v1.6 scaffold, not a BLS threshold signature. It binds
 * the certificate message, signer bitmap, and validator public keys into one
 * fixed-size tag so nodes can cheaply reject malformed compact certificates
 * before deeper checks. A later BLS backend can keep this API shape.
 */
int np_aggregate_build_tag(const uint8_t* message,
                           uint32_t message_size,
                           const np_public_key* validator_keys,
                           const uint8_t* has_validator_key,
                           uint32_t validator_count,
                           uint64_t signer_bitmap,
                           np_aggregate_tag* out_tag);

int np_aggregate_verify_tag(const uint8_t* message,
                            uint32_t message_size,
                            const np_public_key* validator_keys,
                            const uint8_t* has_validator_key,
                            uint32_t validator_count,
                            uint64_t signer_bitmap,
                            const np_aggregate_tag* tag);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_AGGREGATE_H */
