#include "novapulse/c/hash.h"

uint64_t np_mix64(uint64_t value) {
    value += UINT64_C(0x9e3779b97f4a7c15);
    value = (value ^ (value >> 30u)) * UINT64_C(0xbf58476d1ce4e5b9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31u);
}

np_hash256 np_hash_words(const uint64_t* words, size_t count) {
    np_hash256 out;
    out.word[0] = UINT64_C(0x243f6a8885a308d3);
    out.word[1] = UINT64_C(0x13198a2e03707344);
    out.word[2] = UINT64_C(0xa4093822299f31d0);
    out.word[3] = UINT64_C(0x082efa98ec4e6c89);

    if (words == 0) {
        count = 0;
    }

    for (size_t i = 0; i < count; ++i) {
        const uint64_t word = words[i];
        out.word[0] = np_mix64(out.word[0] ^ word);
        out.word[1] = np_mix64(out.word[1] + out.word[0]);
        out.word[2] = np_mix64(out.word[2] ^ out.word[1]);
        out.word[3] = np_mix64(out.word[3] + out.word[2] + word);
    }
    return out;
}

np_hash256 np_hash_pair(np_hash256 left, np_hash256 right) {
    uint64_t words[8];
    for (size_t i = 0; i < 4; ++i) {
        words[i] = left.word[i];
        words[i + 4] = right.word[i];
    }
    return np_hash_words(words, 8);
}

np_hash256 np_hash_bytes(const void* data, size_t size) {
    const unsigned char* bytes = (const unsigned char*)data;
    uint64_t acc = UINT64_C(1469598103934665603);
    if (bytes != 0) {
        for (size_t i = 0; i < size; ++i) {
            acc ^= (uint64_t)bytes[i];
            acc *= UINT64_C(1099511628211);
        }
    }
    const uint64_t words[2] = {acc, (uint64_t)size};
    return np_hash_words(words, 2);
}

int np_hash_equal(np_hash256 left, np_hash256 right) {
    uint64_t diff = 0;
    for (size_t i = 0; i < 4; ++i) {
        diff |= left.word[i] ^ right.word[i];
    }
    return diff == 0 ? 1 : 0;
}
