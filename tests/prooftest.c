#include "novapulse/c/proof.h"
#include "novapulse/c/crypto.h"

#include <stdio.h>
#include <string.h>

static void fill_key(np_public_key* key, uint8_t seed) {
    for (uint32_t i = 0; i < NP_PUBLIC_KEY_BYTES; ++i) key->bytes[i] = (uint8_t)(seed + i * 17u);
}

int main(void) {
    np_public_key pubs[4];
    uint8_t has[4] = {1u, 1u, 1u, 1u};
    for (uint8_t i = 0; i < 4u; ++i) fill_key(&pubs[i], (uint8_t)(11u + i * 31u));

    const uint8_t msg_a[] = "novapulse v2.0 quorum proof object A";
    const uint8_t msg_b[] = "novapulse v2.0 quorum proof object B";
    np_quorum_proof proof_a;
    np_quorum_proof proof_b;

    if (!np_proof_build_compact(msg_a, (uint32_t)strlen((const char*)msg_a), pubs, has, 4u, 3u, 0x7u, &proof_a)) {
        fprintf(stderr, "proof build A failed\n");
        return 1;
    }
    if (!np_proof_verify_compact(msg_a, (uint32_t)strlen((const char*)msg_a), pubs, has, 4u, 3u, 0x7u, &proof_a)) {
        fprintf(stderr, "proof verify A failed\n");
        return 1;
    }
    if (np_proof_build_compact(msg_a, (uint32_t)strlen((const char*)msg_a), pubs, has, 4u, 3u, 0x3u, &proof_b)) {
        fprintf(stderr, "proof accepted under-quorum bitmap\n");
        return 1;
    }
    if (np_proof_verify_compact(msg_b, (uint32_t)strlen((const char*)msg_b), pubs, has, 4u, 3u, 0x7u, &proof_a)) {
        fprintf(stderr, "proof accepted wrong message\n");
        return 1;
    }
    proof_a.backend_kind = NP_PROOF_BACKEND_BLS_READY;
    if (np_proof_verify_compact(msg_a, (uint32_t)strlen((const char*)msg_a), pubs, has, 4u, 3u, 0x7u, &proof_a)) {
        fprintf(stderr, "proof accepted unsupported backend\n");
        return 1;
    }
    proof_a.backend_kind = NP_PROOF_BACKEND_COMPACT_TAG;
    proof_a.proof[0] ^= 0x55u;
    if (np_proof_verify_compact(msg_a, (uint32_t)strlen((const char*)msg_a), pubs, has, 4u, 3u, 0x7u, &proof_a)) {
        fprintf(stderr, "proof accepted malformed tag\n");
        return 1;
    }
    proof_a.proof[0] ^= 0x55u;

    if (!np_proof_build_compact(msg_b, (uint32_t)strlen((const char*)msg_b), pubs, has, 4u, 3u, 0xBu, &proof_b)) {
        fprintf(stderr, "proof build B failed\n");
        return 1;
    }

    const uint8_t* messages[2] = {msg_a, msg_b};
    uint32_t sizes[2] = {(uint32_t)strlen((const char*)msg_a), (uint32_t)strlen((const char*)msg_b)};
    uint64_t bitmaps[2] = {0x7u, 0xBu};
    np_quorum_proof proofs[2] = {proof_a, proof_b};
    np_proof_verify_result result;
    if (!np_proof_batch_verify_compact(messages, sizes, pubs, has, 4u, 3u, bitmaps, proofs, 2u, &result)) {
        fprintf(stderr, "batch verify failed valid=%u invalid=%u malformed=%u\n", result.valid, result.invalid, result.malformed);
        return 1;
    }
    proofs[1].signer_bitmap = 0x7u;
    if (np_proof_batch_verify_compact(messages, sizes, pubs, has, 4u, 3u, bitmaps, proofs, 2u, &result)) {
        fprintf(stderr, "batch accepted tampered signer bitmap\n");
        return 1;
    }
    if (result.invalid == 0u) {
        fprintf(stderr, "batch did not count invalid proof\n");
        return 1;
    }

    printf("prooftest PASS backend=%s checked=%u valid=%u invalid=%u\n", np_crypto_backend(), result.checked, result.valid, result.invalid);
    return 0;
}
