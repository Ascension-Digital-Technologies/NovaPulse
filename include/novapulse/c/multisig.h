#ifndef NOVAPULSE_C_MULTISIG_H
#define NOVAPULSE_C_MULTISIG_H

#include "novapulse/c/crypto.h"
#include "novapulse/c/hash.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_MULTISIG_VERSION 1u
#define NP_MULTISIG_MAX_VALIDATORS 64u

/*
 * Ed25519-set certificate helper.
 *
 * This structure is intentionally fixed-size and C ABI safe. It stores one
 * signature slot per validator index. The signer bitmap determines which slots
 * are active. This is a strict multisig certificate form, not a threshold or
 * aggregate signature: verification checks every signer independently against
 * the genesis validator public key table.
 */
typedef struct np_multisig_certificate {
    uint16_t version;
    uint16_t validator_count;
    uint16_t quorum;
    uint16_t reserved;
    uint64_t signer_bitmap;
    np_hash256 message_hash;
    np_signature signatures[NP_MULTISIG_MAX_VALIDATORS];
} np_multisig_certificate;

typedef struct np_multisig_verify_result {
    uint32_t checked;
    uint32_t valid_signatures;
    uint32_t invalid_signatures;
    uint32_t missing_signatures;
    uint32_t unknown_signers;
    uint32_t under_quorum;
    uint32_t malformed;
} np_multisig_verify_result;

int np_multisig_popcount(uint64_t signer_bitmap);
int np_multisig_bitmap_valid(uint64_t signer_bitmap, uint32_t validator_count, uint32_t quorum);

int np_multisig_init(np_multisig_certificate* out_cert,
                     const uint8_t* message,
                     uint32_t message_size,
                     uint32_t validator_count,
                     uint32_t quorum,
                     uint64_t signer_bitmap);

int np_multisig_sign_slot(np_multisig_certificate* cert,
                          uint32_t signer_index,
                          const np_private_key* private_key,
                          const uint8_t* message,
                          uint32_t message_size);

int np_multisig_build(np_multisig_certificate* out_cert,
                      const uint8_t* message,
                      uint32_t message_size,
                      const np_private_key* private_keys,
                      const uint8_t* has_private_key,
                      uint32_t validator_count,
                      uint32_t quorum,
                      uint64_t signer_bitmap);

int np_multisig_verify(const np_multisig_certificate* cert,
                       const uint8_t* message,
                       uint32_t message_size,
                       const np_public_key* public_keys,
                       const uint8_t* has_public_key,
                       uint32_t validator_count,
                       uint32_t quorum,
                       np_multisig_verify_result* out_result);

/* Compact manifest tag for logging/gossip dedupe. This is not a signature. */
np_hash256 np_multisig_manifest_hash(const np_multisig_certificate* cert);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_MULTISIG_H */
