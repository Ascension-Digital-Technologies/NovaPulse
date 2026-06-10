#include "novapulse/c/proof_backend.h"

#include <string.h>

const char* np_proof_backend_name(uint16_t backend_kind) {
    switch (backend_kind) {
        case NP_PROOF_BACKEND_COMPACT_TAG: return "compact";
        case NP_PROOF_BACKEND_BLS_READY: return "bls-ready";
        case NP_PROOF_BACKEND_ED25519_SET: return "ed25519-set";
        default: return "unknown";
    }
}

int np_proof_backend_available(uint16_t backend_kind) {
    switch (backend_kind) {
        case NP_PROOF_BACKEND_COMPACT_TAG: return 1;
        case NP_PROOF_BACKEND_BLS_READY: return 0;
        case NP_PROOF_BACKEND_ED25519_SET: return 1;
        default: return 0;
    }
}

int np_proof_backend_production_grade(uint16_t backend_kind) {
    if (backend_kind == NP_PROOF_BACKEND_ED25519_SET) {
#if defined(NP_USE_OPENSSL)
        return 1;
#else
        return 0;
#endif
    }
    return 0;
}

int np_proof_backend_parse(const char* name, uint16_t* out_backend_kind) {
    if (name == NULL || out_backend_kind == NULL) return 0;
    if (strcmp(name, "compact") == 0 || strcmp(name, "compact-tag") == 0) {
        *out_backend_kind = NP_PROOF_BACKEND_COMPACT_TAG;
        return 1;
    }
    if (strcmp(name, "ed25519-set") == 0 || strcmp(name, "ed25519") == 0 || strcmp(name, "multisig") == 0) {
        *out_backend_kind = NP_PROOF_BACKEND_ED25519_SET;
        return 1;
    }
    if (strcmp(name, "bls") == 0 || strcmp(name, "bls-ready") == 0 || strcmp(name, "threshold") == 0) {
        *out_backend_kind = NP_PROOF_BACKEND_BLS_READY;
        return 1;
    }
    return 0;
}

np_proof_backend_info np_proof_backend_get(uint16_t backend_kind) {
    np_proof_backend_info info;
    info.backend_kind = backend_kind;
    info.name = np_proof_backend_name(backend_kind);
    info.available = (uint8_t)np_proof_backend_available(backend_kind);
    info.production_grade = (uint8_t)np_proof_backend_production_grade(backend_kind);
    return info;
}

int np_proof_build(uint16_t backend_kind,
                   const uint8_t* message,
                   uint32_t message_size,
                   const np_public_key* validator_keys,
                   const uint8_t* has_validator_key,
                   uint32_t validator_count,
                   uint32_t quorum,
                   uint64_t signer_bitmap,
                   np_quorum_proof* out_proof) {
    if (backend_kind == NP_PROOF_BACKEND_COMPACT_TAG) {
        return np_proof_build_compact(message, message_size, validator_keys, has_validator_key, validator_count, quorum, signer_bitmap, out_proof);
    }
    if (backend_kind == NP_PROOF_BACKEND_ED25519_SET) {
        return np_proof_build_ed25519_set_manifest(message, message_size, validator_keys, has_validator_key, validator_count, quorum, signer_bitmap, out_proof);
    }
    if (out_proof != NULL) memset(out_proof, 0, sizeof(*out_proof));
    return 0;
}

int np_proof_verify(const uint8_t* message,
                    uint32_t message_size,
                    const np_public_key* validator_keys,
                    const uint8_t* has_validator_key,
                    uint32_t validator_count,
                    uint32_t quorum,
                    uint64_t signer_bitmap,
                    const np_quorum_proof* proof) {
    if (proof == NULL) return 0;
    if (proof->backend_kind == NP_PROOF_BACKEND_COMPACT_TAG) {
        return np_proof_verify_compact(message, message_size, validator_keys, has_validator_key, validator_count, quorum, signer_bitmap, proof);
    }
    if (proof->backend_kind == NP_PROOF_BACKEND_ED25519_SET) {
        return np_proof_verify_ed25519_set_manifest(message, message_size, validator_keys, has_validator_key, validator_count, quorum, signer_bitmap, proof);
    }
    return 0;
}

int np_proof_batch_verify(const uint8_t* const* messages,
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
        if (np_proof_verify(messages[i], message_sizes[i], validator_keys, has_validator_key, validator_count, quorum, signer_bitmaps[i], &proofs[i])) {
            out_result->valid++;
        } else {
            out_result->invalid++;
        }
    }
    return out_result->invalid == 0u && out_result->malformed == 0u;
}
