#pragma once

#include "novapulse/lock.hpp"
#include <set>
#include <vector>

namespace novapulse {

/*
 * PulseCertificate is the finalized quorum certificate for one cell order.
 */
struct PulseCertificate final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    TxId tx = 0;
    CellId cell = 0;
    Hash256 orderHash{};
    std::set<ValidatorId> signers;
    std::uint64_t finalizedMs = 0;
};

/*
 * LockKey identifies compatible locks that can aggregate into a certificate.
 */
struct LockKey final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    TxId tx = 0;
    CellId cell = 0;
    Hash256 orderHash{};
};

/*
 * SameLockKey returns true when two locks belong to one certificate group.
 */
bool SameLockKey(const CellLock& left, const CellLock& right) noexcept;

/*
 * BuildCertificate attempts to aggregate a certificate from compatible locks.
 */
bool BuildCertificate(const std::vector<CellLock>& locks, std::uint16_t quorum, std::uint64_t nowMs, PulseCertificate& out);

} // namespace novapulse
