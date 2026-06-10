#include "novapulse/invariant.hpp"
#include <algorithm>
#include <array>
#include <iostream>
#include <set>
#include <vector>

using namespace novapulse;

static Hash256 H(std::uint64_t value) {
    const std::uint64_t words[] = {value};
    return HashWords(words);
}

static bool contains(const std::set<ValidatorId>& s, ValidatorId id) {
    return s.find(id) != s.end();
}

int main() {
    const InvariantConfig config{4, 1};
    const std::array<ValidatorId, 4> validators{0, 1, 2, 3};
    const SlotCell slot{1, 5, 1, 77};
    const ValidatorId byzantine = 0;
    std::vector<std::set<ValidatorId>> quorums;

    for (std::uint32_t mask = 0; mask < (1u << validators.size()); ++mask) {
        std::set<ValidatorId> q;
        for (std::size_t i = 0; i < validators.size(); ++i) {
            if ((mask & (1u << i)) != 0) { q.insert(validators[i]); }
        }
        if (q.size() >= config.Quorum()) { quorums.push_back(q); }
    }

    for (const auto& left : quorums) {
        for (const auto& right : quorums) {
            std::vector<ValidatorId> intersection;
            std::set_intersection(left.begin(), left.end(), right.begin(), right.end(), std::back_inserter(intersection));
            bool hasHonestIntersection = false;
            for (ValidatorId id : intersection) {
                if (id != byzantine) { hasHonestIntersection = true; }
            }
            if (!hasHonestIntersection) {
                std::cerr << "quorum pair lacks honest intersection\n";
                return 1;
            }

            SafetyLedger ledger(config);
            for (ValidatorId id : left) {
                ledger.ObserveLock({slot, 1, id, H(1), id != byzantine});
            }
            for (ValidatorId id : right) {
                ledger.ObserveLock({slot, 2, id, H(2), id != byzantine});
            }
            ledger.ObserveCertificate({slot, 1, H(1), left});
            ledger.ObserveCertificate({slot, 2, H(2), right});
            if (ledger.Report().conflictingCertificates != 1) {
                std::cerr << "conflicting quorum cert not detected\n";
                return 1;
            }
            if (ledger.Report().honestDoubleSigns == 0) {
                std::cerr << "conflict did not require an honest double-sign\n";
                return 1;
            }
            (void)contains;
        }
    }

    std::cout << "byzantinematrixtest PASS\n";
    return 0;
}
