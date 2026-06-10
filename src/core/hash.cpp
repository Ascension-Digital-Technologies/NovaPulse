#include "novapulse/hash.hpp"
#include "novapulse/c/hash.h"
#include <iomanip>
#include <sstream>
#include <vector>

namespace novapulse {

std::uint64_t Mix64(std::uint64_t value) noexcept {
    return np_mix64(value);
}

Hash256 HashWords(std::span<const std::uint64_t> words) noexcept {
    const np_hash256 raw = np_hash_words(words.data(), words.size());
    Hash256 out{};
    for (std::size_t i = 0; i < out.word.size(); ++i) {
        out.word[i] = raw.word[i];
    }
    return out;
}

Hash256 HashPair(const Hash256& left, const Hash256& right) noexcept {
    np_hash256 rawLeft{};
    np_hash256 rawRight{};
    for (std::size_t i = 0; i < 4; ++i) {
        rawLeft.word[i] = left.word[i];
        rawRight.word[i] = right.word[i];
    }
    const np_hash256 raw = np_hash_pair(rawLeft, rawRight);
    Hash256 out{};
    for (std::size_t i = 0; i < out.word.size(); ++i) {
        out.word[i] = raw.word[i];
    }
    return out;
}

Hash256 HashString(std::string_view text) noexcept {
    const np_hash256 raw = np_hash_bytes(text.data(), text.size());
    Hash256 out{};
    for (std::size_t i = 0; i < out.word.size(); ++i) {
        out.word[i] = raw.word[i];
    }
    return out;
}

std::string FormatHash(const Hash256& hash) {
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(16) << hash.word[0];
    return out.str();
}

} // namespace novapulse
