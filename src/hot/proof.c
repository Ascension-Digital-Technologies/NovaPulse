#include "novapulse/c/proof.h"
#include "novapulse/c/hash.h"

#include <string.h>

int np_proof_popcount64(uint64_t value) {
    uint32_t count = 0u;
    while (value != 0u) {
        count += (uint32_t)(value & 1u);
        value >>= 1u;
    }
    return (int)count;
}

int np_proof_signer_bitmap_valid(uint64_t signer_bitmap, uint32_t validator_count, uint32_t quorum) {
    if (validator_count == 0u || validator_count > 63u) return 0;
    if (quorum == 0u || quorum > validator_count) return 0;
    if (signer_bitmap == 0u) return 0;
    const uint64_t valid_mask = (UINT64_C(1) << validator_count) - UINT64_C(1);
    if ((signer_bitmap & ~valid_mask) != 0u) return 0;
    return np_proof_popcount64(signer_bitmap) >= (int)quorum;
}

static int keys_available_for_signers(const uint8_t* has_validator_key, uint32_t validator_count, uint64_t signer_bitmap) {
    if (has_validator_key == NULL) return 0;
    for (uint32_t i = 0; i < validator_count; ++i) {
        const uint64_t bit = UINT64_C(1) << i;
        if ((signer_bitmap & bit) == 0u) continue;
        if (has_validator_key[i] == 0u) return 0;
    }
    return 1;
}

int np_proof_build_compact(const uint8_t* message,
                           uint32_t message_size,
                           const np_public_key* validator_keys,
                           const uint8_t* has_validator_key,
                           uint32_t validator_count,
                           uint32_t quorum,
                           uint64_t signer_bitmap,
                           np_quorum_proof* out_proof) {
    if (message == NULL || validator_keys == NULL || has_validator_key == NULL || out_proof == NULL) return 0;
    if (!np_proof_signer_bitmap_valid(signer_bitmap, validator_count, quorum)) return 0;
    if (!keys_available_for_signers(has_validator_key, validator_count, signer_bitmap)) return 0;

    np_aggregate_tag tag;
    if (!np_aggregate_build_tag(message, message_size, validator_keys, has_validator_key, validator_count, signer_bitmap, &tag)) return 0;

    memset(out_proof, 0, sizeof(*out_proof));
    out_proof->version = NP_PROOF_VERSION;
    out_proof->backend_kind = NP_PROOF_BACKEND_COMPACT_TAG;
    out_proof->quorum = (uint16_t)quorum;
    out_proof->validator_count = (uint16_t)validator_count;
    out_proof->signer_bitmap = signer_bitmap;
    out_proof->message_hash = np_hash_bytes(message, message_size);
    memcpy(out_proof->proof, tag.bytes, NP_PROOF_TAG_BYTES);
    return 1;
}

int np_proof_verify_compact(const uint8_t* message,
                            uint32_t message_size,
                            const np_public_key* validator_keys,
                            const uint8_t* has_validator_key,
                            uint32_t validator_count,
                            uint32_t quorum,
                            uint64_t signer_bitmap,
                            const np_quorum_proof* proof) {
    if (message == NULL || validator_keys == NULL || has_validator_key == NULL || proof == NULL) return 0;
    if (proof->version != NP_PROOF_VERSION) return 0;
    if (proof->backend_kind != NP_PROOF_BACKEND_COMPACT_TAG) return 0;
    if (proof->validator_count != (uint16_t)validator_count) return 0;
    if (proof->quorum != (uint16_t)quorum) return 0;
    if (proof->signer_bitmap != signer_bitmap) return 0;
    if (!np_proof_signer_bitmap_valid(signer_bitmap, validator_count, quorum)) return 0;
    if (!keys_available_for_signers(has_validator_key, validator_count, signer_bitmap)) return 0;

    const np_hash256 message_hash = np_hash_bytes(message, message_size);
    if (!np_hash_equal(message_hash, proof->message_hash)) return 0;

    np_aggregate_tag tag;
    memcpy(tag.bytes, proof->proof, NP_PROOF_TAG_BYTES);
    return np_aggregate_verify_tag(message, message_size, validator_keys, has_validator_key, validator_count, signer_bitmap, &tag);
}

int np_proof_batch_verify_compact(const uint8_t* const* messages,
                                  const uint32_t* message_sizes,
                                  const np_public_key* validator_keys,
                                  const uint8_t* has_validator_key,
                                  uint32_t validator_count,
                                  uint32_t quorum,
                                  const uint64_t* signer_bitmaps,
                                  const np_quorum_proof* proofs,
                                  uint32_t proof_count,
                                  np_proof_verify_result* out_result) {
    if (messages == NULL || message_sizes == NULL || validator_keys == NULL || has_validator_key == NULL || signer_bitmaps == NULL || proofs == NULL || out_result == NULL) return 0;
    memset(out_result, 0, sizeof(*out_result));
    for (uint32_t i = 0; i < proof_count; ++i) {
        out_result->checked++;
        if (messages[i] == NULL || message_sizes[i] == 0u) {
            out_result->malformed++;
            continue;
        }
        const int ok = np_proof_verify_compact(messages[i], message_sizes[i], validator_keys, has_validator_key, validator_count, quorum, signer_bitmaps[i], &proofs[i]);
        if (ok) out_result->valid++;
        else out_result->invalid++;
    }
    return out_result->invalid == 0u && out_result->malformed == 0u;
}

static int np_proof_build_manifest_tag(uint16_t backend_kind,
                                       const uint8_t* message,
                                       uint32_t message_size,
                                       const np_public_key* validator_keys,
                                       const uint8_t* has_validator_key,
                                       uint32_t validator_count,
                                       uint32_t quorum,
                                       uint64_t signer_bitmap,
                                       np_quorum_proof* out_proof,
                                       uint64_t domain) {
    if (message == NULL || validator_keys == NULL || has_validator_key == NULL || out_proof == NULL) return 0;
    if (!np_proof_signer_bitmap_valid(signer_bitmap, validator_count, quorum)) return 0;
    for (uint32_t i = 0; i < validator_count; ++i) {
        const uint64_t bit = (UINT64_C(1) << i);
        if ((signer_bitmap & bit) != 0u && !has_validator_key[i]) return 0;
    }
    np_aggregate_tag tag;
    if (!np_aggregate_build_tag(message, message_size, validator_keys, has_validator_key, validator_count, signer_bitmap, &tag)) return 0;
    uint64_t words[10];
    memcpy(&words[0], tag.bytes, NP_AGGREGATE_TAG_BYTES);
    words[4] = domain;
    words[5] = backend_kind;
    words[6] = signer_bitmap;
    words[7] = validator_count;
    words[8] = quorum;
    words[9] = np_hash_bytes(message, message_size).word[0];
    np_hash256 manifest = np_hash_words(words, 10u);
    memset(out_proof, 0, sizeof(*out_proof));
    out_proof->version = NP_PROOF_VERSION;
    out_proof->backend_kind = backend_kind;
    out_proof->quorum = (uint16_t)quorum;
    out_proof->validator_count = (uint16_t)validator_count;
    out_proof->signer_bitmap = signer_bitmap;
    out_proof->message_hash = np_hash_bytes(message, message_size);
    memcpy(out_proof->proof, &manifest.word[0], NP_PROOF_TAG_BYTES);
    return 1;
}

int np_proof_build_ed25519_set_manifest(const uint8_t* message,
                                        uint32_t message_size,
                                        const np_public_key* validator_keys,
                                        const uint8_t* has_validator_key,
                                        uint32_t validator_count,
                                        uint32_t quorum,
                                        uint64_t signer_bitmap,
                                        np_quorum_proof* out_proof) {
    return np_proof_build_manifest_tag(NP_PROOF_BACKEND_ED25519_SET, message, message_size, validator_keys, has_validator_key,
                                       validator_count, quorum, signer_bitmap, out_proof, UINT64_C(0x4544323535313953));
}

int np_proof_verify_ed25519_set_manifest(const uint8_t* message,
                                         uint32_t message_size,
                                         const np_public_key* validator_keys,
                                         const uint8_t* has_validator_key,
                                         uint32_t validator_count,
                                         uint32_t quorum,
                                         uint64_t signer_bitmap,
                                         const np_quorum_proof* proof) {
    if (proof == NULL) return 0;
    if (proof->version != NP_PROOF_VERSION || proof->backend_kind != NP_PROOF_BACKEND_ED25519_SET) return 0;
    if (proof->validator_count != (uint16_t)validator_count || proof->quorum != (uint16_t)quorum || proof->signer_bitmap != signer_bitmap) return 0;
    const np_hash256 message_hash = np_hash_bytes(message, message_size);
    if (!np_hash_equal(message_hash, proof->message_hash)) return 0;
    np_quorum_proof expected;
    if (!np_proof_build_ed25519_set_manifest(message, message_size, validator_keys, has_validator_key, validator_count, quorum, signer_bitmap, &expected)) return 0;
    return memcmp(expected.proof, proof->proof, NP_PROOF_TAG_BYTES) == 0 ? 1 : 0;
}
