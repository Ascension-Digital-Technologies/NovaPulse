#include "novapulse/c/multisig.h"

#include <string.h>

int np_multisig_popcount(uint64_t signer_bitmap) {
    int count = 0;
    while (signer_bitmap != 0u) {
        count += (int)(signer_bitmap & 1u);
        signer_bitmap >>= 1u;
    }
    return count;
}

int np_multisig_bitmap_valid(uint64_t signer_bitmap, uint32_t validator_count, uint32_t quorum) {
    if (validator_count == 0u || validator_count > NP_MULTISIG_MAX_VALIDATORS) return 0;
    if (quorum == 0u || quorum > validator_count) return 0;
    if (validator_count < 64u && (signer_bitmap >> validator_count) != 0u) return 0;
    return np_multisig_popcount(signer_bitmap) >= (int)quorum;
}

int np_multisig_init(np_multisig_certificate* out_cert,
                     const uint8_t* message,
                     uint32_t message_size,
                     uint32_t validator_count,
                     uint32_t quorum,
                     uint64_t signer_bitmap) {
    if (out_cert == 0 || message == 0 || message_size == 0u) return 0;
    if (!np_multisig_bitmap_valid(signer_bitmap, validator_count, quorum)) return 0;
    memset(out_cert, 0, sizeof(*out_cert));
    out_cert->version = NP_MULTISIG_VERSION;
    out_cert->validator_count = (uint16_t)validator_count;
    out_cert->quorum = (uint16_t)quorum;
    out_cert->signer_bitmap = signer_bitmap;
    out_cert->message_hash = np_hash_bytes(message, message_size);
    return 1;
}

int np_multisig_sign_slot(np_multisig_certificate* cert,
                          uint32_t signer_index,
                          const np_private_key* private_key,
                          const uint8_t* message,
                          uint32_t message_size) {
    if (cert == 0 || private_key == 0 || message == 0 || message_size == 0u) return 0;
    if (signer_index >= cert->validator_count || signer_index >= NP_MULTISIG_MAX_VALIDATORS) return 0;
    const uint64_t bit = (UINT64_C(1) << signer_index);
    if ((cert->signer_bitmap & bit) == 0u) return 0;
    const np_hash256 message_hash = np_hash_bytes(message, message_size);
    if (!np_hash_equal(message_hash, cert->message_hash)) return 0;
    return np_crypto_sign(private_key, message, message_size, &cert->signatures[signer_index]);
}

int np_multisig_build(np_multisig_certificate* out_cert,
                      const uint8_t* message,
                      uint32_t message_size,
                      const np_private_key* private_keys,
                      const uint8_t* has_private_key,
                      uint32_t validator_count,
                      uint32_t quorum,
                      uint64_t signer_bitmap) {
    if (out_cert == 0 || private_keys == 0 || has_private_key == 0) return 0;
    if (!np_multisig_init(out_cert, message, message_size, validator_count, quorum, signer_bitmap)) return 0;
    for (uint32_t i = 0; i < validator_count; ++i) {
        const uint64_t bit = (UINT64_C(1) << i);
        if ((signer_bitmap & bit) == 0u) continue;
        if (!has_private_key[i]) return 0;
        if (!np_multisig_sign_slot(out_cert, i, &private_keys[i], message, message_size)) return 0;
    }
    return 1;
}

int np_multisig_verify(const np_multisig_certificate* cert,
                       const uint8_t* message,
                       uint32_t message_size,
                       const np_public_key* public_keys,
                       const uint8_t* has_public_key,
                       uint32_t validator_count,
                       uint32_t quorum,
                       np_multisig_verify_result* out_result) {
    if (out_result != 0) memset(out_result, 0, sizeof(*out_result));
    if (cert == 0 || message == 0 || message_size == 0u || public_keys == 0 || has_public_key == 0 || out_result == 0) return 0;
    out_result->checked = 1u;
    if (cert->version != NP_MULTISIG_VERSION || cert->validator_count != (uint16_t)validator_count || cert->quorum != (uint16_t)quorum) {
        out_result->malformed++;
        return 0;
    }
    if (!np_multisig_bitmap_valid(cert->signer_bitmap, validator_count, quorum)) {
        out_result->under_quorum++;
        return 0;
    }
    const np_hash256 message_hash = np_hash_bytes(message, message_size);
    if (!np_hash_equal(message_hash, cert->message_hash)) {
        out_result->malformed++;
        return 0;
    }
    for (uint32_t i = 0; i < validator_count; ++i) {
        const uint64_t bit = (UINT64_C(1) << i);
        if ((cert->signer_bitmap & bit) == 0u) continue;
        if (!has_public_key[i]) {
            out_result->unknown_signers++;
            continue;
        }
        if (np_crypto_verify(&public_keys[i], message, message_size, &cert->signatures[i])) {
            out_result->valid_signatures++;
        } else {
            int all_zero = 1;
            for (uint32_t j = 0; j < NP_SIGNATURE_BYTES; ++j) {
                if (cert->signatures[i].bytes[j] != 0u) { all_zero = 0; break; }
            }
            if (all_zero) out_result->missing_signatures++;
            else out_result->invalid_signatures++;
        }
    }
    return out_result->valid_signatures >= quorum && out_result->invalid_signatures == 0u && out_result->missing_signatures == 0u && out_result->unknown_signers == 0u && out_result->malformed == 0u;
}

np_hash256 np_multisig_manifest_hash(const np_multisig_certificate* cert) {
    if (cert == 0) {
        const uint64_t zero = 0;
        return np_hash_words(&zero, 1u);
    }
    uint64_t words[8];
    words[0] = cert->version;
    words[1] = cert->validator_count;
    words[2] = cert->quorum;
    words[3] = cert->signer_bitmap;
    words[4] = cert->message_hash.word[0];
    words[5] = cert->message_hash.word[1];
    words[6] = cert->message_hash.word[2];
    words[7] = cert->message_hash.word[3];
    np_hash256 h = np_hash_words(words, 8u);
    for (uint32_t i = 0; i < cert->validator_count && i < NP_MULTISIG_MAX_VALIDATORS; ++i) {
        const uint64_t bit = (UINT64_C(1) << i);
        if ((cert->signer_bitmap & bit) == 0u) continue;
        uint64_t sig_words[8];
        memcpy(sig_words, cert->signatures[i].bytes, NP_SIGNATURE_BYTES);
        np_hash256 sh = np_hash_words(sig_words, 8u);
        uint64_t mix[8] = {h.word[0], h.word[1], h.word[2], h.word[3], sh.word[0], sh.word[1], sh.word[2], sh.word[3]};
        h = np_hash_words(mix, 8u);
    }
    return h;
}
