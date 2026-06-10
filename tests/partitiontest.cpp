#include "novapulse/invariant.hpp"
#include <iostream>

using namespace novapulse;

int main() {
    const InvariantConfig config{4, 1};
    if (CertificatePossibleFromPartition(2, config)) {
        std::cerr << "2/2 partition incorrectly able to finalize with quorum 3\n";
        return 1;
    }
    if (!CertificatePossibleFromPartition(3, config)) {
        std::cerr << "3/1 partition should be able to finalize one side\n";
        return 1;
    }

    const SlotCell slot{1, 44, 0, 1234};
    const Hash256 left = HashString("left-order");
    const Hash256 right = HashString("right-order");

    SafetyLedger honestSide(config);
    honestSide.ObserveCertificate({slot, 1, left, {0, 1, 2}});
    if (!honestSide.Report().Passed()) {
        std::cerr << "valid majority-side cert rejected\n";
        return 1;
    }

    SafetyLedger minoritySide(config);
    minoritySide.ObserveCertificate({slot, 2, right, {2, 3}});
    if (minoritySide.Report().underQuorumCertificates != 1) {
        std::cerr << "minority partition under-quorum cert not rejected\n";
        return 1;
    }

    SafetyLedger combined(config);
    combined.ObserveCertificate({slot, 1, left, {0, 1, 2}});
    combined.ObserveCertificate({slot, 2, right, {2, 3}});
    if (combined.Report().conflictingCertificates != 0 || combined.Report().underQuorumCertificates != 1) {
        std::cerr << "partition safety accounting wrong\n";
        return 1;
    }

    std::cout << "partitiontest PASS\n";
    return 0;
}
