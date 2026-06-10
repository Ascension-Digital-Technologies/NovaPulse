#include <cstdint>
#include <iostream>
#include <unordered_map>

struct RecoveryKey {
    uint64_t batch;
    uint64_t cell;
    uint16_t lane;
    uint32_t reason;
    bool operator==(const RecoveryKey& other) const noexcept {
        return batch == other.batch && cell == other.cell && lane == other.lane && reason == other.reason;
    }
};

struct RecoveryKeyHash {
    std::size_t operator()(const RecoveryKey& key) const noexcept {
        return static_cast<std::size_t>(key.batch ^ (key.cell << 1u) ^ (static_cast<uint64_t>(key.lane) << 32u) ^ key.reason);
    }
};

static uint16_t pop64(uint64_t value) {
    uint16_t count = 0;
    while (value != 0) { value &= value - 1u; ++count; }
    return count;
}

int main() {
    constexpr uint16_t quorum = 3;
    std::unordered_map<RecoveryKey, uint64_t, RecoveryKeyHash> votes;
    const RecoveryKey key{7, 99, 2, 1};
    votes[key] |= UINT64_C(1) << 0;
    votes[key] |= UINT64_C(1) << 1;
    if (pop64(votes[key]) >= quorum) { std::cerr << "premature recovery cert\n"; return 1; }
    votes[key] |= UINT64_C(1) << 2;
    if (pop64(votes[key]) < quorum) { std::cerr << "recovery quorum not detected\n"; return 1; }
    const uint64_t before = votes[key];
    votes[key] |= UINT64_C(1) << 2;
    if (votes[key] != before) { std::cerr << "duplicate recovery vote changed bitmap\n"; return 1; }
    std::cout << "recoverytest PASS\n";
    return 0;
}
