#include "novapulse/c/crypto.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    np_keypair keys;
    np_signature sig;
    const uint8_t msg[] = "novapulse signed-frame test";
    if (!np_crypto_generate_keypair(&keys)) { fprintf(stderr, "keygen failed\n"); return 1; }
    if (!np_crypto_sign(&keys.private_key, msg, (uint32_t)sizeof(msg), &sig)) { fprintf(stderr, "sign failed\n"); return 1; }
    if (!np_crypto_verify(&keys.public_key, msg, (uint32_t)sizeof(msg), &sig)) { fprintf(stderr, "verify failed\n"); return 1; }
    uint8_t tampered[sizeof(msg)];
    memcpy(tampered, msg, sizeof(msg));
    tampered[3] ^= 0x55u;
    if (np_crypto_verify(&keys.public_key, tampered, (uint32_t)sizeof(tampered), &sig)) { fprintf(stderr, "tamper accepted\n"); return 1; }
    char hex[NP_HEX_PUBLIC_KEY_CHARS + 1u];
    if (!np_crypto_hex_encode(keys.public_key.bytes, NP_PUBLIC_KEY_BYTES, hex, sizeof(hex))) return 1;
    uint8_t decoded[NP_PUBLIC_KEY_BYTES];
    uint32_t decoded_count = 0;
    if (!np_crypto_hex_decode(hex, decoded, sizeof(decoded), &decoded_count) || decoded_count != NP_PUBLIC_KEY_BYTES) return 1;
    if (memcmp(decoded, keys.public_key.bytes, NP_PUBLIC_KEY_BYTES) != 0) return 1;
    printf("cryptotest PASS backend=%s\n", np_crypto_backend());
    return 0;
}
