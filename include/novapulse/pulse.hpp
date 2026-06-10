#pragma once

#include "novapulse/types.hpp"
#include <vector>

namespace novapulse {

/*
 * Transaction is the simulator's minimal user operation.
 */
struct Transaction final {
    TxId id = 0;
    std::uint64_t createdMs = 0;
    LaneId lane = 0;
    CellId cell = 0;
    TransactionClass klass = TransactionClass::Green;
    Hash256 digest{};
};

/*
 * PulseFrame is the signed validator observation for one lane and pulse.
 */
struct PulseFrame final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    ValidatorId validator = 0;
    Hash256 txRoot{};
    Hash256 availabilityRoot{};
    Hash256 conflictRoot{};
    Hash256 observedFrontier{};
    std::uint64_t vrfEntropy = 0;
};

/*
 * PulseCandidate is the deterministic lock candidate derived from pulse data.
 */
struct PulseCandidate final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    TxId tx = 0;
    CellId cell = 0;
    TransactionClass klass = TransactionClass::Green;
    Hash256 orderHash{};
    std::uint64_t createdMs = 0;
};

/*
 * BuildOrderHash creates the deterministic order hash for a pulse candidate.
 */
Hash256 BuildOrderHash(EpochNumber epoch, PulseNumber pulse, LaneId lane, TxId tx, CellId cell, std::uint64_t entropy) noexcept;

} // namespace novapulse
