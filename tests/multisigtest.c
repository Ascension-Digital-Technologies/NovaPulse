#include "novapulse/c/multisig.h"
#include "novapulse/c/proof_backend.h"

#include <stdio.h>
#include <string.h>

static int expect(int condition, const char* what) {
    if (!condition) {
        fprintf(stderr, "multisigtest failed: %s\n", what);
        return 1;
    }
    return 0;
}

int main(void) {
    np_keypair keys[4];
    np_public_key pubs[4];
    np_private_key privs[4];
    uint8_t has_pub[4] = {1, 1, 1, 1};
    uint8_t has_priv[4] = {1, 1, 1, 1};
    for (int i = 0; i < 4; ++i) {
        if (expect(np_crypto_generate_keypair(&keys[i]) != 0, "key generation")) return 1;
        pubs[i] = keys[i].public_key;
        privs[i] = keys[i].private_key;
    }

    const uint8_t message[] = "novapulse certificate payload v4.6";
    const uint32_t message_size = (uint32_t)strlen((const char*)message);
    const uint64_t quorum_bitmap = 0x7u; /* validators 0, 1, 2 */

    np_multisig_certificate cert;
    if (expect(np_multisig_build(&cert, message, message_size, privs, has_priv, 4u, 3u, quorum_bitmap) != 0, "build quorum cert")) return 1;

    np_multisig_verify_result result;
    if (expect(np_multisig_verify(&cert, message, message_size, pubs, has_pub, 4u, 3u, &result) != 0, "verify quorum cert")) return 1;
    if (expect(result.valid_signatures == 3u, "valid signature count")) return 1;

    np_multisig_certificate tampered = cert;
    tampered.signatures[1].bytes[0] ^= 0x44u;
    if (expect(np_multisig_verify(&tampered, message, message_size, pubs, has_pub, 4u, 3u, &result) == 0, "tampered signature rejected")) return 1;
    if (expect(result.invalid_signatures == 1u, "invalid signature counted")) return 1;

    np_multisig_certificate under;
    if (expect(np_multisig_build(&under, message, message_size, privs, has_priv, 4u, 3u, 0x3u) == 0, "under quorum rejected at build")) return 1;

    uint8_t missing_pub[4] = {1, 0, 1, 1};
    if (expect(np_multisig_verify(&cert, message, message_size, pubs, missing_pub, 4u, 3u, &result) == 0, "unknown signer rejected")) return 1;
    if (expect(result.unknown_signers == 1u, "unknown signer counted")) return 1;

    np_hash256 manifest = np_multisig_manifest_hash(&cert);
    if (expect(manifest.word[0] != 0u || manifest.word[1] != 0u, "manifest digest nonzero")) return 1;

    uint16_t backend = 0;
    if (expect(np_proof_backend_parse("ed25519-set", &backend) != 0 && backend == NP_PROOF_BACKEND_ED25519_SET, "parse ed25519-set backend")) return 1;
    if (expect(np_proof_backend_available(NP_PROOF_BACKEND_ED25519_SET) != 0, "ed25519-set backend available")) return 1;

    np_quorum_proof proof;
    if (expect(np_proof_build(NP_PROOF_BACKEND_ED25519_SET, message, message_size, pubs, has_pub, 4u, 3u, quorum_bitmap, &proof) != 0, "build ed25519-set proof manifest")) return 1;
    if (expect(proof.backend_kind == NP_PROOF_BACKEND_ED25519_SET, "proof backend kind")) return 1;
    if (expect(np_proof_verify(message, message_size, pubs, has_pub, 4u, 3u, quorum_bitmap, &proof) != 0, "verify ed25519-set proof manifest")) return 1;
    proof.proof[0] ^= 0x11u;
    if (expect(np_proof_verify(message, message_size, pubs, has_pub, 4u, 3u, quorum_bitmap, &proof) == 0, "tampered proof manifest rejected")) return 1;

    printf("multisigtest PASS backend=%s crypto=%s production=%d valid=%u\n",
           np_proof_backend_name(NP_PROOF_BACKEND_ED25519_SET),
           np_crypto_backend(),
           np_proof_backend_production_grade(NP_PROOF_BACKEND_ED25519_SET),
           result.valid_signatures);
    return 0;
}
