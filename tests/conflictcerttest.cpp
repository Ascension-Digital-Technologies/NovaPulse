#include "novapulse/invariant.hpp"
#include <iostream>
#include <set>

using namespace novapulse;

static Hash256 H(std::uint64_t value) {
    const std::uint64_t words[] = {value, value + 1};
    return HashWords(words);
}

int main() {
    const InvariantConfig config{7, 2};
    if (!config.Valid() || config.Quorum() != 5) {
        std::cerr << "bad 7-validator quorum config\n";
        return 1;
    }
    if (QuorumIntersectionHonestLowerBound(config) != 1) {
        std::cerr << "7-validator honest intersection lower bound wrong\n";
        return 1;
    }

    const SlotCell slot{1, 100, 4, 555};
    const std::set<ValidatorId> left{0, 1, 2, 3, 4};
    const std::set<ValidatorId> right{2, 3, 4, 5, 6};

    SafetyLedger ledger(config);
    ledger.ObserveCertificate({slot, 10, H(10), left});
    ledger.ObserveCertificate({slot, 11, H(11), right});
    if (ledger.Report().conflictingCertificates != 1 || ledger.Report().Passed()) {
        std::cerr << "conflicting certificate pair not detected\n";
        return 1;
    }

    SafetyLedger under(config);
    under.ObserveCertificate({slot, 12, H(12), {0, 1, 2, 3}});
    if (under.Report().underQuorumCertificates != 1) {
        std::cerr << "under-quorum 7-validator certificate accepted\n";
        return 1;
    }

    std::cout << "conflictcerttest PASS\n";
    return 0;
}
