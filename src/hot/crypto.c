#include "novapulse/c/crypto.h"
#include "novapulse/c/hash.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#if defined(NP_USE_OPENSSL)
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

const char* np_crypto_backend(void) {
#if defined(NP_USE_OPENSSL)
    return "openssl-ed25519";
#else
    return "dev-hash-signature";
#endif
}

static int np_hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int np_crypto_hex_encode(const uint8_t* bytes, uint32_t byte_count, char* out_hex, uint32_t out_capacity) {
    static const char* alphabet = "0123456789abcdef";
    if (bytes == 0 || out_hex == 0 || out_capacity < byte_count * 2u + 1u) return 0;
    for (uint32_t i = 0; i < byte_count; ++i) {
        out_hex[i * 2u + 0u] = alphabet[(bytes[i] >> 4u) & 0x0fu];
        out_hex[i * 2u + 1u] = alphabet[bytes[i] & 0x0fu];
    }
    out_hex[byte_count * 2u] = '\0';
    return 1;
}

int np_crypto_hex_decode(const char* hex, uint8_t* out_bytes, uint32_t out_capacity, uint32_t* out_count) {
    if (hex == 0 || out_bytes == 0) return 0;
    uint32_t len = 0;
    while (hex[len] != '\0' && hex[len] != '\n' && hex[len] != '\r') ++len;
    if ((len & 1u) != 0u) return 0;
    const uint32_t bytes = len / 2u;
    if (bytes > out_capacity) return 0;
    for (uint32_t i = 0; i < bytes; ++i) {
        const int hi = np_hex_value(hex[i * 2u + 0u]);
        const int lo = np_hex_value(hex[i * 2u + 1u]);
        if (hi < 0 || lo < 0) return 0;
        out_bytes[i] = (uint8_t)((hi << 4) | lo);
    }
    if (out_count != 0) *out_count = bytes;
    return 1;
}

#if defined(NP_USE_OPENSSL)
int np_crypto_generate_keypair(np_keypair* out_keypair) {
    if (out_keypair == 0) return 0;
    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, 0);
    if (ctx == 0) return 0;
    EVP_PKEY* pkey = 0;
    int ok = EVP_PKEY_keygen_init(ctx) == 1 && EVP_PKEY_keygen(ctx, &pkey) == 1;
    EVP_PKEY_CTX_free(ctx);
    if (!ok || pkey == 0) return 0;
    size_t priv_len = NP_PRIVATE_KEY_BYTES;
    size_t pub_len = NP_PUBLIC_KEY_BYTES;
    ok = EVP_PKEY_get_raw_private_key(pkey, out_keypair->private_key.bytes, &priv_len) == 1 &&
         EVP_PKEY_get_raw_public_key(pkey, out_keypair->public_key.bytes, &pub_len) == 1 &&
         priv_len == NP_PRIVATE_KEY_BYTES && pub_len == NP_PUBLIC_KEY_BYTES;
    EVP_PKEY_free(pkey);
    return ok ? 1 : 0;
}

int np_crypto_sign(const np_private_key* private_key, const uint8_t* message, uint32_t message_size, np_signature* out_signature) {
    if (private_key == 0 || message == 0 || out_signature == 0) return 0;
    EVP_PKEY* pkey = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, 0, private_key->bytes, NP_PRIVATE_KEY_BYTES);
    if (pkey == 0) return 0;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == 0) { EVP_PKEY_free(pkey); return 0; }
    size_t sig_len = NP_SIGNATURE_BYTES;
    int ok = EVP_DigestSignInit(ctx, 0, 0, 0, pkey) == 1 &&
             EVP_DigestSign(ctx, out_signature->bytes, &sig_len, message, message_size) == 1 &&
             sig_len == NP_SIGNATURE_BYTES;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    return ok ? 1 : 0;
}

int np_crypto_verify(const np_public_key* public_key, const uint8_t* message, uint32_t message_size, const np_signature* signature) {
    if (public_key == 0 || message == 0 || signature == 0) return 0;
    EVP_PKEY* pkey = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, 0, public_key->bytes, NP_PUBLIC_KEY_BYTES);
    if (pkey == 0) return 0;
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (ctx == 0) { EVP_PKEY_free(pkey); return 0; }
    int ok = EVP_DigestVerifyInit(ctx, 0, 0, 0, pkey) == 1 &&
             EVP_DigestVerify(ctx, signature->bytes, NP_SIGNATURE_BYTES, message, message_size) == 1;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pkey);
    return ok ? 1 : 0;
}
#else
/* Development fallback. It enforces signed-frame plumbing without providing production asymmetric security. */
static void np_fill_dev_random(uint8_t* out, uint32_t n) {
    uint64_t seed = (uint64_t)time(0) ^ (uintptr_t)out ^ UINT64_C(0xa5db3c79297bf913);
    for (uint32_t i = 0; i < n; i += 8u) {
        seed = np_mix64(seed + i + UINT64_C(0x9e3779b97f4a7c15));
        const uint32_t chunk = (n - i) < 8u ? (n - i) : 8u;
        memcpy(out + i, &seed, chunk);
    }
}

int np_crypto_generate_keypair(np_keypair* out_keypair) {
    if (out_keypair == 0) return 0;
    np_fill_dev_random(out_keypair->private_key.bytes, NP_PRIVATE_KEY_BYTES);
    np_hash256 h = np_hash_bytes(out_keypair->private_key.bytes, NP_PRIVATE_KEY_BYTES);
    memcpy(out_keypair->public_key.bytes, &h.word[0], NP_PUBLIC_KEY_BYTES);
    return 1;
}

int np_crypto_sign(const np_private_key* private_key, const uint8_t* message, uint32_t message_size, np_signature* out_signature) {
    if (private_key == 0 || message == 0 || out_signature == 0) return 0;
    np_hash256 pub = np_hash_bytes(private_key->bytes, NP_PRIVATE_KEY_BYTES);
    uint64_t words[8];
    memcpy(&words[0], &pub.word[0], 32u);
    np_hash256 msg = np_hash_bytes(message, message_size);
    words[4] = msg.word[0]; words[5] = msg.word[1]; words[6] = msg.word[2]; words[7] = msg.word[3];
    np_hash256 a = np_hash_words(words, 8u);
    words[4] ^= UINT64_C(0x5151515151515151); words[5] ^= UINT64_C(0xa3a3a3a3a3a3a3a3);
    np_hash256 b = np_hash_words(words, 8u);
    memcpy(out_signature->bytes + 0u, &a.word[0], 32u);
    memcpy(out_signature->bytes + 32u, &b.word[0], 32u);
    return 1;
}

int np_crypto_verify(const np_public_key* public_key, const uint8_t* message, uint32_t message_size, const np_signature* signature) {
    if (public_key == 0 || message == 0 || signature == 0) return 0;
    uint64_t words[8];
    memcpy(&words[0], public_key->bytes, 32u);
    np_hash256 msg = np_hash_bytes(message, message_size);
    words[4] = msg.word[0]; words[5] = msg.word[1]; words[6] = msg.word[2]; words[7] = msg.word[3];
    np_hash256 a = np_hash_words(words, 8u);
    words[4] ^= UINT64_C(0x5151515151515151); words[5] ^= UINT64_C(0xa3a3a3a3a3a3a3a3);
    np_hash256 b = np_hash_words(words, 8u);
    uint8_t expected[NP_SIGNATURE_BYTES];
    memcpy(expected + 0u, &a.word[0], 32u);
    memcpy(expected + 32u, &b.word[0], 32u);
    return memcmp(expected, signature->bytes, NP_SIGNATURE_BYTES) == 0 ? 1 : 0;
}
#endif
