#include "novapulse/invariant.hpp"
#include <algorithm>
#include <iostream>
#include <vector>

using namespace novapulse;

static RecoveryCandidate C(TxId tx, CellId cell, const char* text) {
    RecoveryCandidate c{};
    c.tx = tx;
    c.cell = cell;
    c.orderHash = HashString(text);
    return c;
}

int main() {
    std::vector<RecoveryCandidate> a{C(3, 9, "gamma"), C(1, 9, "alpha"), C(2, 9, "beta")};
    std::vector<RecoveryCandidate> b = a;
    std::reverse(b.begin(), b.end());
    std::vector<RecoveryCandidate> c{a[1], a[2], a[0]};

    const RecoveryCandidate wa = DeterministicRecoveryWinner(a);
    const RecoveryCandidate wb = DeterministicRecoveryWinner(b);
    const RecoveryCandidate wc = DeterministicRecoveryWinner(c);
    if (wa.tx != wb.tx || wa.tx != wc.tx || wa.orderHash != wb.orderHash || wa.orderHash != wc.orderHash) {
        std::cerr << "recovery winner diverged by observation order\n";
        return 1;
    }

    bool threw = false;
    try {
        (void)DeterministicRecoveryWinner({});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    if (!threw) {
        std::cerr << "empty recovery set accepted\n";
        return 1;
    }

    std::cout << "recoveryconvergencetest PASS\n";
    return 0;
}
