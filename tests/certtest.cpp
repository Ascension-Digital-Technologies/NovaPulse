#include "novapulse/c/hash.h"

#include <cstdint>
#include <iostream>
#include <unordered_set>

static uint16_t pop64(uint64_t value) {
    uint16_t count = 0;
    while (value != 0) { value &= value - 1u; ++count; }
    return count;
}

static bool validate_signers(uint16_t validators, uint16_t faults, uint64_t signers) {
    const uint64_t mask = validators >= 64 ? UINT64_MAX : ((UINT64_C(1) << validators) - 1u);
    const uint16_t quorum = static_cast<uint16_t>(2u * faults + 1u);
    return signers != 0 && (signers & ~mask) == 0 && pop64(signers) >= quorum;
}

static uint64_t replay_key(uint64_t batch, uint64_t low, uint64_t high, uint16_t lane) {
    return np_mix64(batch ^ np_mix64(low) ^ np_mix64(high) ^ (static_cast<uint64_t>(lane) << 48u));
}

int main() {
    if (!validate_signers(4, 1, 0b0111u)) { std::cerr << "valid quorum rejected\n"; return 1; }
    if (validate_signers(4, 1, 0b0011u)) { std::cerr << "under-quorum accepted\n"; return 1; }
    if (validate_signers(4, 1, 0b10000u | 0b0111u)) { std::cerr << "unknown signer accepted\n"; return 1; }
    std::unordered_set<uint64_t> seen;
    const uint64_t k = replay_key(42, 10, 11, 2);
    if (!seen.insert(k).second) return 1;
    if (seen.insert(k).second) { std::cerr << "replay accepted\n"; return 1; }
    std::cout << "certtest PASS\n";
    return 0;
}
