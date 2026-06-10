#include "novapulse/c/proof_backend.h"

#include <stdio.h>
#include <string.h>

static void fill_keys(np_public_key* pubs, uint8_t* has, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        has[i] = 1u;
        for (uint32_t j = 0; j < NP_PUBLIC_KEY_BYTES; ++j) pubs[i].bytes[j] = (uint8_t)(0x31u + i * 17u + j);
    }
}

int main(void) {
    np_public_key pubs[4];
    uint8_t has[4];
    fill_keys(pubs, has, 4u);

    uint16_t backend = 0;
    if (!np_proof_backend_parse("compact", &backend) || backend != NP_PROOF_BACKEND_COMPACT_TAG) {
        fprintf(stderr, "compact backend parse failed\n");
        return 1;
    }
    if (!np_proof_backend_available(backend)) {
        fprintf(stderr, "compact backend unavailable\n");
        return 1;
    }
    if (np_proof_backend_production_grade(backend)) {
        fprintf(stderr, "compact dev backend incorrectly marked production\n");
        return 1;
    }


    if (!np_proof_backend_parse("ed25519-set", &backend) || backend != NP_PROOF_BACKEND_ED25519_SET) {
        fprintf(stderr, "ed25519-set backend parse failed\n");
        return 1;
    }
    if (!np_proof_backend_available(backend)) {
        fprintf(stderr, "ed25519-set backend should be available\n");
        return 1;
    }

    if (!np_proof_backend_parse("bls-ready", &backend) || backend != NP_PROOF_BACKEND_BLS_READY) {
        fprintf(stderr, "bls-ready backend parse failed\n");
        return 1;
    }
    if (np_proof_backend_available(backend)) {
        fprintf(stderr, "bls-ready backend should be unavailable until linked\n");
        return 1;
    }

    const uint8_t msg[] = "novapulse v2.0 pluggable quorum backend";
    np_quorum_proof proof;
    if (!np_proof_build(NP_PROOF_BACKEND_COMPACT_TAG, msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "generic proof build failed\n");
        return 1;
    }
    if (!np_proof_verify(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "generic proof verify failed\n");
        return 1;
    }

    if (!np_proof_build(NP_PROOF_BACKEND_ED25519_SET, msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "ed25519-set proof manifest build failed\n");
        return 1;
    }
    if (!np_proof_verify(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "ed25519-set proof manifest verify failed\n");
        return 1;
    }

    proof.backend_kind = NP_PROOF_BACKEND_BLS_READY;
    if (np_proof_verify(msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "unsupported proof backend accepted\n");
        return 1;
    }
    if (np_proof_build(NP_PROOF_BACKEND_BLS_READY, msg, (uint32_t)strlen((const char*)msg), pubs, has, 4u, 3u, 0x7u, &proof)) {
        fprintf(stderr, "unavailable backend built a proof\n");
        return 1;
    }

    const uint8_t* messages[2] = {msg, msg};
    const uint32_t sizes[2] = {(uint32_t)strlen((const char*)msg), (uint32_t)strlen((const char*)msg)};
    uint64_t bitmaps[2] = {0x7u, 0xBu};
    np_quorum_proof proofs[2];
    if (!np_proof_build(NP_PROOF_BACKEND_COMPACT_TAG, messages[0], sizes[0], pubs, has, 4u, 3u, bitmaps[0], &proofs[0])) return 1;
    if (!np_proof_build(NP_PROOF_BACKEND_COMPACT_TAG, messages[1], sizes[1], pubs, has, 4u, 3u, bitmaps[1], &proofs[1])) return 1;
    proofs[1].proof[3] ^= 0xE1u;
    np_proof_verify_result result;
    if (np_proof_batch_verify(messages, sizes, pubs, has, 4u, 3u, bitmaps, proofs, 2u, &result)) {
        fprintf(stderr, "batch accepted malformed second proof\n");
        return 1;
    }
    if (result.checked != 2u || result.valid != 1u || result.invalid != 1u) {
        fprintf(stderr, "unexpected batch result checked=%u valid=%u invalid=%u malformed=%u\n", result.checked, result.valid, result.invalid, result.malformed);
        return 1;
    }

    printf("proofbackendtest PASS active=%s ed25519_available=%d ed25519_prod=%d bls_available=%d checked=%u valid=%u invalid=%u\n",
           np_proof_backend_name(NP_PROOF_BACKEND_COMPACT_TAG),
           np_proof_backend_available(NP_PROOF_BACKEND_ED25519_SET),
           np_proof_backend_production_grade(NP_PROOF_BACKEND_ED25519_SET),
           np_proof_backend_available(NP_PROOF_BACKEND_BLS_READY),
           result.checked, result.valid, result.invalid);
    return 0;
}
