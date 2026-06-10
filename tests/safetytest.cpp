#include "novapulse/cert.hpp"
#include "novapulse/hash.hpp"
#include <iostream>

/*
 * safetytest verifies that a quorum certificate cannot be created from fewer
 * than 2f+1 compatible lock signers in the v0.1 aggregation rule.
 */
int main() {
    const std::uint16_t quorum = 3;
    const std::uint64_t words[] = {1, 2, 3};
    const novapulse::Hash256 order = novapulse::HashWords(words);

    std::vector<novapulse::CellLock> twoLocks;
    for (novapulse::ValidatorId signer = 0; signer < 2; ++signer) {
        novapulse::CellLock lock{};
        lock.epoch = 1;
        lock.pulse = 1;
        lock.lane = 0;
        lock.tx = 7;
        lock.cell = 9;
        lock.signer = signer;
        lock.orderHash = order;
        lock.signedMs = 100;
        twoLocks.push_back(lock);
    }

    novapulse::PulseCertificate cert{};
    if (novapulse::BuildCertificate(twoLocks, quorum, 100, cert)) {
        std::cerr << "safetytest failed: certificate built below quorum\n";
        return 1;
    }

    novapulse::CellLock third = twoLocks.front();
    third.signer = 2;
    twoLocks.push_back(third);

    if (!novapulse::BuildCertificate(twoLocks, quorum, 120, cert)) {
        std::cerr << "safetytest failed: certificate not built at quorum\n";
        return 1;
    }

    std::cout << "safetytest PASS\n";
    return 0;
}
