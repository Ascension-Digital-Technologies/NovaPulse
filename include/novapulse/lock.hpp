#pragma once

#include "novapulse/pulse.hpp"
#include <unordered_map>

namespace novapulse {

/*
 * CellLock is a validator's fast-path signature share in simulator form.
 */
struct CellLock final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    TxId tx = 0;
    CellId cell = 0;
    ValidatorId signer = 0;
    Hash256 orderHash{};
    std::uint64_t signedMs = 0;
    bool equivocated = false;
};

/*
 * LockTable enforces the primary NovaPulse safety rule for one validator.
 */
class LockTable final {
public:
    /*
     * CanSign returns true if the cell has no incompatible lock.
     */
    bool CanSign(CellId cell, const Hash256& orderHash) const noexcept;

    /*
     * Remember records a compatible cell lock.
     */
    void Remember(CellId cell, const Hash256& orderHash);

    /*
     * Size returns the number of locked cells.
     */
    std::size_t Size() const noexcept;

private:
    std::unordered_map<CellId, Hash256> locks_;
};

} // namespace novapulse
