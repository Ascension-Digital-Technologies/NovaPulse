#ifndef NOVAPULSE_C_PROOF_H
#define NOVAPULSE_C_PROOF_H

#include "novapulse/c/abi.h"
#include "novapulse/c/aggregate.h"
#include "novapulse/c/crypto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_PROOF_VERSION 1u
#define NP_PROOF_TAG_BYTES NP_AGGREGATE_TAG_BYTES

enum np_proof_backend_kind {
    NP_PROOF_BACKEND_COMPACT_TAG = 1,
    NP_PROOF_BACKEND_BLS_READY = 2,
    NP_PROOF_BACKEND_ED25519_SET = 3
};

/*
 * BLS-ready quorum proof object.
 *
 * v2.6 still uses the deterministic compact-tag backend, but all certificate
 * tiles now call this proof interface rather than directly depending on the
 * tag scaffold. A future BLS/threshold backend can fill the same object shape:
 * backend_kind, signer_bitmap, quorum, message_hash, and fixed proof bytes.
 */
typedef struct np_quorum_proof {
    uint16_t version;
    uint16_t backend_kind;
    uint16_t quorum;
    uint16_t validator_count;
    uint64_t signer_bitmap;
    np_hash256 message_hash;
    uint8_t proof[NP_PROOF_TAG_BYTES];
} np_quorum_proof;

typedef struct np_proof_verify_result {
    uint32_t checked;
    uint32_t valid;
    uint32_t invalid;
    uint32_t malformed;
} np_proof_verify_result;

int np_proof_popcount64(uint64_t value);
int np_proof_signer_bitmap_valid(uint64_t signer_bitmap, uint32_t validator_count, uint32_t quorum);

int np_proof_build_compact(const uint8_t* message,
                           uint32_t message_size,
                           const np_public_key* validator_keys,
                           const uint8_t* has_validator_key,
                           uint32_t validator_count,
                           uint32_t quorum,
                           uint64_t signer_bitmap,
                           np_quorum_proof* out_proof);

int np_proof_verify_compact(const uint8_t* message,
                            uint32_t message_size,
                            const np_public_key* validator_keys,
                            const uint8_t* has_validator_key,
                            uint32_t validator_count,
                            uint32_t quorum,
                            uint64_t signer_bitmap,
                            const np_quorum_proof* proof);

int np_proof_batch_verify_compact(const uint8_t* const* messages,
                                  const uint32_t* message_sizes,
                                  const np_public_key* validator_keys,
                                  const uint8_t* has_validator_key,
                                  uint32_t validator_count,
                                  uint32_t quorum,
                                  const uint64_t* signer_bitmaps,
                                  const np_quorum_proof* proofs,
                                  uint32_t proof_count,
                                  np_proof_verify_result* out_result);

int np_proof_build_ed25519_set_manifest(const uint8_t* message,
                                        uint32_t message_size,
                                        const np_public_key* validator_keys,
                                        const uint8_t* has_validator_key,
                                        uint32_t validator_count,
                                        uint32_t quorum,
                                        uint64_t signer_bitmap,
                                        np_quorum_proof* out_proof);

int np_proof_verify_ed25519_set_manifest(const uint8_t* message,
                                         uint32_t message_size,
                                         const np_public_key* validator_keys,
                                         const uint8_t* has_validator_key,
                                         uint32_t validator_count,
                                         uint32_t quorum,
                                         uint64_t signer_bitmap,
                                         const np_quorum_proof* proof);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_PROOF_H */
