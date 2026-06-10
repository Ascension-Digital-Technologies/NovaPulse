#include "novapulse/invariant.hpp"
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace novapulse {

std::uint16_t InvariantConfig::Quorum() const noexcept {
    return static_cast<std::uint16_t>(2u * faults + 1u);
}

bool InvariantConfig::Valid() const noexcept {
    return validators > 0 && validators >= static_cast<std::uint16_t>(3u * faults + 1u) && Quorum() <= validators;
}

std::size_t SlotCellHash::operator()(const SlotCell& key) const noexcept {
    return static_cast<std::size_t>(Mix64(key.epoch ^ Mix64(key.pulse) ^
        (static_cast<std::uint64_t>(key.lane) << 48u) ^ Mix64(key.cell)));
}

std::size_t SignerKeyHash::operator()(const SignerKey& key) const noexcept {
    const SlotCellHash slotHash{};
    return static_cast<std::size_t>(Mix64(static_cast<std::uint64_t>(slotHash(key.slot)) ^ key.signer));
}

bool InvariantReport::Passed() const noexcept {
    return violations.empty() && honestDoubleSigns == 0 && conflictingCertificates == 0 &&
           underQuorumCertificates == 0 && unknownSigners == 0 && duplicateSigners == 0 &&
           divergentRecoveryWinners == 0;
}

void InvariantReport::AddViolation(std::string message) {
    violations.push_back(std::move(message));
}

SafetyLedger::SafetyLedger(InvariantConfig config) : config_(config) {
    if (!config_.Valid()) {
        throw std::invalid_argument("invalid invariant validator configuration");
    }
}

void SafetyLedger::ObserveLock(const LockObservation& lock) {
    ++report_.locksObserved;
    if (lock.signer >= config_.validators) {
        ++report_.unknownSigners;
        report_.AddViolation("lock signer outside validator set");
        return;
    }

    const SignerKey key{lock.slot, lock.signer};
    const auto found = signedLocks_.find(key);
    if (found == signedLocks_.end()) {
        signedLocks_.emplace(key, lock.orderHash);
        return;
    }

    if (found->second != lock.orderHash && lock.honest) {
        ++report_.honestDoubleSigns;
        std::ostringstream message;
        message << "honest validator " << lock.signer << " double-signed incompatible lock";
        report_.AddViolation(message.str());
    }
}

bool SafetyLedger::ValidateSigners(const std::set<ValidatorId>& signers) {
    if (signers.size() < config_.Quorum()) {
        ++report_.underQuorumCertificates;
        report_.AddViolation("certificate under quorum");
        return false;
    }

    for (ValidatorId signer : signers) {
        if (signer >= config_.validators) {
            ++report_.unknownSigners;
            report_.AddViolation("certificate signer outside validator set");
            return false;
        }
    }

    return true;
}

void SafetyLedger::ObserveCertificate(const CertificateObservation& cert) {
    ++report_.certificatesObserved;
    if (!ValidateSigners(cert.signers)) {
        return;
    }

    const auto found = finalizedCells_.find(cert.slot);
    if (found == finalizedCells_.end()) {
        finalizedCells_.emplace(cert.slot, cert.orderHash);
        return;
    }

    if (found->second != cert.orderHash) {
        ++report_.conflictingCertificates;
        report_.AddViolation("conflicting certificate for same epoch/pulse/lane/cell");
    }
}

const InvariantReport& SafetyLedger::Report() const noexcept {
    return report_;
}

Hash256 RecoverySortHash(const RecoveryCandidate& candidate) noexcept {
    const std::uint64_t words[] = {
        candidate.tx,
        candidate.cell,
        candidate.orderHash.word[0],
        candidate.orderHash.word[1],
        candidate.orderHash.word[2],
        candidate.orderHash.word[3]
    };
    return HashWords(words);
}

RecoveryCandidate DeterministicRecoveryWinner(std::vector<RecoveryCandidate> candidates) {
    if (candidates.empty()) {
        throw std::invalid_argument("recovery candidate list must not be empty");
    }

    auto less = [](const RecoveryCandidate& left, const RecoveryCandidate& right) noexcept {
        const Hash256 leftHash = RecoverySortHash(left);
        const Hash256 rightHash = RecoverySortHash(right);
        if (leftHash.word != rightHash.word) {
            return leftHash.word < rightHash.word;
        }
        return left.tx < right.tx;
    };

    return *std::min_element(candidates.begin(), candidates.end(), less);
}

std::uint16_t QuorumIntersectionHonestLowerBound(const InvariantConfig& config) noexcept {
    if (!config.Valid()) {
        return 0;
    }
    const std::uint16_t q = config.Quorum();
    const std::uint16_t intersection = static_cast<std::uint16_t>((2u * q > config.validators) ? (2u * q - config.validators) : 0u);
    if (intersection <= config.faults) {
        return 0;
    }
    return static_cast<std::uint16_t>(intersection - config.faults);
}

bool CertificatePossibleFromPartition(std::uint16_t partitionSize, const InvariantConfig& config) noexcept {
    return config.Valid() && partitionSize >= config.Quorum();
}

} // namespace novapulse
