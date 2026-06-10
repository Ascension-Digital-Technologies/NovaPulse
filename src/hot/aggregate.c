#include "novapulse/c/aggregate.h"
#include "novapulse/c/hash.h"

#include <string.h>

static void mix_bytes(uint64_t* state, const uint8_t* bytes, uint32_t size) {
    uint64_t lane = UINT64_C(0x9E3779B97F4A7C15);
    for (uint32_t i = 0; i < size; ++i) {
        lane ^= ((uint64_t)bytes[i] + UINT64_C(0x9E3779B97F4A7C15) + (lane << 6u) + (lane >> 2u));
        if ((i & 7u) == 7u) {
            *state = np_mix64(*state ^ lane ^ (uint64_t)i);
            lane = UINT64_C(0xD1B54A32D192ED03) ^ *state;
        }
    }
    *state = np_mix64(*state ^ lane ^ (uint64_t)size);
}

int np_aggregate_build_tag(const uint8_t* message,
                           uint32_t message_size,
                           const np_public_key* validator_keys,
                           const uint8_t* has_validator_key,
                           uint32_t validator_count,
                           uint64_t signer_bitmap,
                           np_aggregate_tag* out_tag) {
    if (out_tag == NULL || message == NULL || validator_keys == NULL || has_validator_key == NULL) return 0;
    if (validator_count > 63u || signer_bitmap == 0u) return 0;

    uint64_t state[4];
    state[0] = UINT64_C(0x4E50414747303130) ^ signer_bitmap;
    state[1] = UINT64_C(0x4345525441474730) ^ (uint64_t)message_size;
    state[2] = UINT64_C(0x51554F52554D5447) ^ (uint64_t)validator_count;
    state[3] = UINT64_C(0x50554C534544414E);

    const np_hash256 message_hash = np_hash_bytes(message, message_size);
    for (uint32_t i = 0; i < 4u; ++i) {
        state[i] = np_mix64(state[i] ^ message_hash.word[i]);
    }
    mix_bytes(&state[0], message, message_size);
    state[1] = np_mix64(state[1] ^ state[0]);

    for (uint32_t i = 0; i < validator_count; ++i) {
        const uint64_t bit = UINT64_C(1) << i;
        if ((signer_bitmap & bit) == 0u) continue;
        if (has_validator_key[i] == 0u) return 0;
        state[i & 3u] ^= np_mix64(bit ^ state[(i + 1u) & 3u]);
        mix_bytes(&state[(i + 2u) & 3u], validator_keys[i].bytes, NP_PUBLIC_KEY_BYTES);
    }

    for (uint32_t i = 0; i < 4u; ++i) {
        state[i] = np_mix64(state[i] ^ state[(i + 1u) & 3u] ^ UINT64_C(0xA0761D6478BD642F));
        memcpy(out_tag->bytes + (i * 8u), &state[i], 8u);
    }
    return 1;
}

int np_aggregate_verify_tag(const uint8_t* message,
                            uint32_t message_size,
                            const np_public_key* validator_keys,
                            const uint8_t* has_validator_key,
                            uint32_t validator_count,
                            uint64_t signer_bitmap,
                            const np_aggregate_tag* tag) {
    if (tag == NULL) return 0;
    np_aggregate_tag expected;
    if (!np_aggregate_build_tag(message, message_size, validator_keys, has_validator_key, validator_count, signer_bitmap, &expected)) return 0;
    uint8_t diff = 0u;
    for (uint32_t i = 0; i < NP_AGGREGATE_TAG_BYTES; ++i) diff |= (uint8_t)(expected.bytes[i] ^ tag->bytes[i]);
    return diff == 0u;
}
