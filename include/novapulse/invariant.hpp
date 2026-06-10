#pragma once

#include "novapulse/cert.hpp"
#include "novapulse/hash.hpp"
#include <cstdint>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace novapulse {

/*
 * InvariantConfig captures the validator-set assumptions used by the formal
 * test harness.  NovaPulse safety requires n >= 3f + 1 and quorum = 2f + 1.
 */
struct InvariantConfig final {
    std::uint16_t validators = 4;
    std::uint16_t faults = 1;

    std::uint16_t Quorum() const noexcept;
    bool Valid() const noexcept;
};

/*
 * SlotCell identifies one conflict domain inside one pulse.  Certificates for
 * the same SlotCell must never finalize two different order hashes.
 */
struct SlotCell final {
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    CellId cell = 0;

    friend bool operator==(const SlotCell& left, const SlotCell& right) noexcept {
        return left.epoch == right.epoch && left.pulse == right.pulse &&
               left.lane == right.lane && left.cell == right.cell;
    }
};

/*
 * SlotCellHash is a deterministic hash adapter for invariant maps.
 */
struct SlotCellHash final {
    std::size_t operator()(const SlotCell& key) const noexcept;
};

/*
 * SignerKey identifies one validator's signed lock inside a pulse/cell domain.
 */
struct SignerKey final {
    SlotCell slot;
    ValidatorId signer = 0;

    friend bool operator==(const SignerKey& left, const SignerKey& right) noexcept {
        return left.signer == right.signer && left.slot == right.slot;
    }
};

/*
 * SignerKeyHash is a deterministic hash adapter for signed-lock maps.
 */
struct SignerKeyHash final {
    std::size_t operator()(const SignerKey& key) const noexcept;
};

/*
 * LockObservation is a normalized signed-lock event for safety checking.
 */
struct LockObservation final {
    SlotCell slot;
    TxId tx = 0;
    ValidatorId signer = 0;
    Hash256 orderHash{};
    bool honest = true;
};

/*
 * CertificateObservation is a normalized finality certificate event.
 */
struct CertificateObservation final {
    SlotCell slot;
    TxId tx = 0;
    Hash256 orderHash{};
    std::set<ValidatorId> signers;
};

/*
 * RecoveryCandidate is one candidate outcome in the deterministic recovery
 * order.  The lowest RecoverySortHash wins, with tx id as a final tie-breaker.
 */
struct RecoveryCandidate final {
    TxId tx = 0;
    CellId cell = 0;
    Hash256 orderHash{};
};

/*
 * InvariantReport captures counters and detailed violation names.  Tests and
 * tools should require report.Passed() before considering a scenario safe.
 */
struct InvariantReport final {
    std::uint64_t locksObserved = 0;
    std::uint64_t certificatesObserved = 0;
    std::uint64_t recoveryDecisions = 0;
    std::uint64_t honestDoubleSigns = 0;
    std::uint64_t conflictingCertificates = 0;
    std::uint64_t underQuorumCertificates = 0;
    std::uint64_t unknownSigners = 0;
    std::uint64_t duplicateSigners = 0;
    std::uint64_t divergentRecoveryWinners = 0;
    std::vector<std::string> violations;

    bool Passed() const noexcept;
    void AddViolation(std::string message);
};

/*
 * SafetyLedger incrementally checks NovaPulse's most important invariants:
 * honest validators never double-sign incompatible locks, certificates are
 * quorum-valid, and one pulse/cell never finalizes two different order hashes.
 */
class SafetyLedger final {
public:
    explicit SafetyLedger(InvariantConfig config);

    void ObserveLock(const LockObservation& lock);
    void ObserveCertificate(const CertificateObservation& cert);

    const InvariantReport& Report() const noexcept;

private:
    InvariantConfig config_;
    InvariantReport report_;
    std::unordered_map<SignerKey, Hash256, SignerKeyHash> signedLocks_;
    std::unordered_map<SlotCell, Hash256, SlotCellHash> finalizedCells_;

    bool ValidateSigners(const std::set<ValidatorId>& signers);
};

/*
 * DeterministicRecoveryWinner picks the same recovery winner regardless of the
 * order in which honest nodes receive candidate evidence.
 */
RecoveryCandidate DeterministicRecoveryWinner(std::vector<RecoveryCandidate> candidates);

/*
 * RecoverySortHash returns the deterministic ordering key used by recovery.
 */
Hash256 RecoverySortHash(const RecoveryCandidate& candidate) noexcept;

/*
 * QuorumIntersectionHonestLowerBound returns the minimum honest validators in
 * the intersection of two quorums for the configured n/f/quorum model.
 */
std::uint16_t QuorumIntersectionHonestLowerBound(const InvariantConfig& config) noexcept;

/*
 * CertificatePossibleFromPartition returns true only if one side of a partition
 * has enough validators to form a quorum certificate.
 */
bool CertificatePossibleFromPartition(std::uint16_t partitionSize, const InvariantConfig& config) noexcept;

} // namespace novapulse
