#pragma once

#include "novapulse/types.hpp"
#include <cstdint>
#include <span>
#include <string_view>

namespace novapulse {

/*
 * Mix64 is a deterministic non-cryptographic mixer for simulation.
 * It is not suitable for production signatures, consensus commitments, or DA
 * roots, but it keeps the prototype portable and dependency-free.
 */
std::uint64_t Mix64(std::uint64_t value) noexcept;

/*
 * HashWords produces a simulator Hash256 from a sequence of 64-bit words.
 */
Hash256 HashWords(std::span<const std::uint64_t> words) noexcept;

/*
 * HashPair combines two Hash256 values into one simulator digest.
 */
Hash256 HashPair(const Hash256& left, const Hash256& right) noexcept;

/*
 * HashString creates a simulator digest from text.
 */
Hash256 HashString(std::string_view text) noexcept;

} // namespace novapulse
