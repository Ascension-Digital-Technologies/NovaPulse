#ifndef NOVAPULSE_C_PROOF_BACKEND_H
#define NOVAPULSE_C_PROOF_BACKEND_H

#include "novapulse/c/proof.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Pluggable quorum-proof backend boundary.
 *
 * v2.6 keeps the shipped backend as COMPACT_TAG. The BLS_READY backend is
 * registered as a first-class backend kind, but reports unavailable until an
 * audited BLS/threshold implementation is linked in. The node and tests call
 * this generic backend API so the backend can be swapped without touching the
 * tile graph.
 */
typedef struct np_proof_backend_info {
    uint16_t backend_kind;
    const char* name;
    uint8_t available;
    uint8_t production_grade;
} np_proof_backend_info;

const char* np_proof_backend_name(uint16_t backend_kind);
int np_proof_backend_available(uint16_t backend_kind);
int np_proof_backend_production_grade(uint16_t backend_kind);
int np_proof_backend_parse(const char* name, uint16_t* out_backend_kind);
np_proof_backend_info np_proof_backend_get(uint16_t backend_kind);

int np_proof_build(uint16_t backend_kind,
                   const uint8_t* message,
                   uint32_t message_size,
                   const np_public_key* validator_keys,
                   const uint8_t* has_validator_key,
                   uint32_t validator_count,
                   uint32_t quorum,
                   uint64_t signer_bitmap,
                   np_quorum_proof* out_proof);

int np_proof_verify(const uint8_t* message,
                    uint32_t message_size,
                    const np_public_key* validator_keys,
                    const uint8_t* has_validator_key,
                    uint32_t validator_count,
                    uint32_t quorum,
                    uint64_t signer_bitmap,
                    const np_quorum_proof* proof);

int np_proof_batch_verify(const uint8_t* const* messages,
                          const uint32_t* message_sizes,
                          const np_public_key* validator_keys,
                          const uint8_t* has_validator_key,
                          uint32_t validator_count,
                          uint32_t quorum,
                          const uint64_t* signer_bitmaps,
                          const np_quorum_proof* proofs,
                          uint32_t proof_count,
                          np_proof_verify_result* out_result);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_PROOF_BACKEND_H */
