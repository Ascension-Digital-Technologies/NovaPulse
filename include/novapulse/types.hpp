#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace novapulse {

/*
 * NovaPulse core type aliases.
 * These types are intentionally small and explicit so the hot path can later be
 * moved into pinned tiles without changing protocol semantics.
 */
using ValidatorId = std::uint16_t;
using LaneId = std::uint16_t;
using PulseNumber = std::uint64_t;
using EpochNumber = std::uint64_t;
using CellId = std::uint64_t;
using TxId = std::uint64_t;

/*
 * Hash256 is the simulator hash container.
 * Production builds should replace the simulator hash function with BLAKE3 or
 * another audited cryptographic digest while keeping this fixed-width shape.
 */
struct Hash256 final {
    std::array<std::uint64_t, 4> word{};

    friend bool operator==(const Hash256& left, const Hash256& right) noexcept {
        return left.word == right.word;
    }

    friend bool operator!=(const Hash256& left, const Hash256& right) noexcept {
        return !(left == right);
    }
};

/*
 * TransactionClass separates fast-path safe work from ambiguous or invalid work.
 */
enum class TransactionClass : std::uint8_t {
    Green = 0,
    Yellow = 1,
    Red = 2
};

/*
 * FrameKind is the external network protocol family.
 */
enum class FrameKind : std::uint16_t {
    TxBatch = 1,
    PulseFrame = 2,
    CellLock = 3,
    PulseCertificate = 4,
    RecoveryFrame = 5,
    RecoveryVote = 6,
    RecoveryCert = 7,
    DataRequest = 8,
    DataShard = 9,
    PeerHello = 10,
    PeerStatus = 11
};

/*
 * TileKind is the internal PulseDancer pipeline family.
 */
enum class TileKind : std::uint16_t {
    Net = 1,
    Parse = 2,
    Verify = 3,
    Classify = 4,
    Pulse = 5,
    Lock = 6,
    Cert = 7,
    Finality = 8,
    Recover = 9,
    Execute = 10,
    Store = 11,
    Metrics = 12
};

/*
 * SimulatorStatus records whether a run preserved the consensus invariants.
 */
enum class SimulatorStatus : std::uint8_t {
    Pass = 0,
    Fail = 1
};

/*
 * FormatHash returns a short operator-friendly digest string.
 */
std::string FormatHash(const Hash256& hash);

} // namespace novapulse
