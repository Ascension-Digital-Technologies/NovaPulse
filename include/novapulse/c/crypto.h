#ifndef NOVAPULSE_C_CRYPTO_H
#define NOVAPULSE_C_CRYPTO_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NP_PUBLIC_KEY_BYTES 32u
#define NP_PRIVATE_KEY_BYTES 32u
#define NP_SIGNATURE_BYTES 64u
#define NP_HEX_PUBLIC_KEY_CHARS (NP_PUBLIC_KEY_BYTES * 2u)
#define NP_HEX_PRIVATE_KEY_CHARS (NP_PRIVATE_KEY_BYTES * 2u)
#define NP_HEX_SIGNATURE_CHARS (NP_SIGNATURE_BYTES * 2u)

typedef struct np_public_key {
    uint8_t bytes[NP_PUBLIC_KEY_BYTES];
} np_public_key;

typedef struct np_private_key {
    uint8_t bytes[NP_PRIVATE_KEY_BYTES];
} np_private_key;

typedef struct np_signature {
    uint8_t bytes[NP_SIGNATURE_BYTES];
} np_signature;

typedef struct np_keypair {
    np_public_key public_key;
    np_private_key private_key;
} np_keypair;

/* Returns a short backend string, normally "openssl-ed25519" or "dev-hash-signature". */
const char* np_crypto_backend(void);

/* Generates a validator keypair. Uses OpenSSL Ed25519 when available. */
int np_crypto_generate_keypair(np_keypair* out_keypair);

/* Signs exactly one message buffer. */
int np_crypto_sign(const np_private_key* private_key, const uint8_t* message, uint32_t message_size, np_signature* out_signature);

/* Verifies exactly one message buffer with the validator public key. */
int np_crypto_verify(const np_public_key* public_key, const uint8_t* message, uint32_t message_size, const np_signature* signature);

/* Hex helpers for key/genesis files. Output buffer must have 2*n + 1 bytes. */
int np_crypto_hex_encode(const uint8_t* bytes, uint32_t byte_count, char* out_hex, uint32_t out_capacity);
int np_crypto_hex_decode(const char* hex, uint8_t* out_bytes, uint32_t out_capacity, uint32_t* out_count);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_CRYPTO_H */
