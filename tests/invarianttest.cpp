#include "novapulse/invariant.hpp"
#include <iostream>
#include <vector>

using namespace novapulse;

static Hash256 H(std::uint64_t value) {
    const std::uint64_t words[] = {value, value ^ 0xA5A5A5A5u};
    return HashWords(words);
}

int main() {
    const InvariantConfig config{4, 1};
    if (!config.Valid() || config.Quorum() != 3) {
        std::cerr << "bad quorum config\n";
        return 1;
    }
    if (QuorumIntersectionHonestLowerBound(config) != 1) {
        std::cerr << "quorum intersection lower bound wrong\n";
        return 1;
    }

    SafetyLedger ledger(config);
    const SlotCell slot{1, 7, 2, 99};
    ledger.ObserveLock({slot, 10, 0, H(10), true});
    ledger.ObserveLock({slot, 10, 0, H(10), true});
    if (!ledger.Report().Passed()) {
        std::cerr << "duplicate compatible honest lock rejected\n";
        return 1;
    }

    ledger.ObserveCertificate({slot, 10, H(10), {0, 1, 2}});
    if (!ledger.Report().Passed()) {
        std::cerr << "valid certificate rejected\n";
        return 1;
    }

    SafetyLedger under(config);
    under.ObserveCertificate({slot, 10, H(10), {0, 1}});
    if (under.Report().underQuorumCertificates != 1 || under.Report().Passed()) {
        std::cerr << "under-quorum certificate not detected\n";
        return 1;
    }

    SafetyLedger unknown(config);
    unknown.ObserveCertificate({slot, 10, H(10), {0, 1, 4}});
    if (unknown.Report().unknownSigners != 1 || unknown.Report().Passed()) {
        std::cerr << "unknown signer not detected\n";
        return 1;
    }

    SafetyLedger doubleSign(config);
    doubleSign.ObserveLock({slot, 10, 1, H(10), true});
    doubleSign.ObserveLock({slot, 11, 1, H(11), true});
    if (doubleSign.Report().honestDoubleSigns != 1 || doubleSign.Report().Passed()) {
        std::cerr << "honest double-sign not detected\n";
        return 1;
    }

    SafetyLedger conflict(config);
    conflict.ObserveCertificate({slot, 10, H(10), {0, 1, 2}});
    conflict.ObserveCertificate({slot, 11, H(11), {1, 2, 3}});
    if (conflict.Report().conflictingCertificates != 1 || conflict.Report().Passed()) {
        std::cerr << "conflicting certificate not detected\n";
        return 1;
    }

    const SlotCell nextPulse{1, 8, 2, 99};
    SafetyLedger sequential(config);
    sequential.ObserveCertificate({slot, 10, H(10), {0, 1, 2}});
    sequential.ObserveCertificate({nextPulse, 11, H(11), {0, 1, 2}});
    if (!sequential.Report().Passed()) {
        std::cerr << "sequential same-cell cert across pulses incorrectly rejected\n";
        return 1;
    }

    std::cout << "invarianttest PASS\n";
    return 0;
}
