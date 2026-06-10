#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

struct Config {
    std::string walDir = "data";
    uint16_t validator = 0;
    uint16_t validators = 4;
    uint16_t faults = 1;
};

uint16_t PopCount64(uint64_t value) {
#ifdef _WIN32
    uint16_t count = 0;
    while (value != 0u) { value &= value - 1u; ++count; }
    return count;
#else
    return static_cast<uint16_t>(__builtin_popcountll(value));
#endif
}

uint16_t Quorum(const Config& c) { return static_cast<uint16_t>(2u * c.faults + 1u); }

std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string part;
    std::istringstream in(s);
    while (std::getline(in, part, sep)) out.push_back(part);
    return out;
}

Config ParseArgs(int argc, char** argv) {
    Config c{};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--wal-dir") c.walDir = need("--wal-dir");
        else if (arg == "--validator") c.validator = static_cast<uint16_t>(std::stoul(need("--validator")));
        else if (arg == "--validators") c.validators = static_cast<uint16_t>(std::stoul(need("--validators")));
        else if (arg == "--faults") c.faults = static_cast<uint16_t>(std::stoul(need("--faults")));
        else if (arg == "--help") {
            std::cout << "novareplay --wal-dir data --validator 0 [--validators 4 --faults 1]\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown argument: " + arg);
    }
    return c;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Config c = ParseArgs(argc, argv);
        const std::string prefix = c.walDir + "/validator-" + std::to_string(c.validator) + "-";
        const std::string certIndexPath = prefix + "cert-index.wal";
        const std::string certPath = prefix + "certs.wal";
        std::unordered_set<uint64_t> replayKeys;
        uint64_t indexLines = 0;
        uint64_t duplicateIndex = 0;
        uint64_t invalidBitmap = 0;
        uint64_t certLines = 0;
        uint64_t txFinalized = 0;

        std::ifstream index(certIndexPath);
        if (index) {
            std::string line;
            while (std::getline(index, line)) {
                if (line.empty()) continue;
                const auto parts = Split(line, ',');
                if (parts.size() < 4u) continue;
                const uint64_t replayKey = std::stoull(parts[0]);
                const uint64_t signers = std::stoull(parts[3]);
                if (PopCount64(signers) < Quorum(c)) ++invalidBitmap;
                if (!replayKeys.insert(replayKey).second) ++duplicateIndex;
                ++indexLines;
            }
        }

        std::ifstream certs(certPath);
        if (certs) {
            std::string line;
            while (std::getline(certs, line)) {
                if (line.empty()) continue;
                const auto parts = Split(line, ',');
                if (parts.size() < 3u) continue;
                txFinalized += std::stoull(parts[2]);
                ++certLines;
            }
        }

        std::cout << "NovaPulse replay verifier v4.6.0\n";
        std::cout << "wal_dir           " << c.walDir << "\n";
        std::cout << "validator         " << c.validator << "\n";
        std::cout << "validators        " << c.validators << " faults=" << c.faults << " quorum=" << Quorum(c) << "\n";
        std::cout << "cert_index_lines  " << indexLines << "\n";
        std::cout << "certs_lines       " << certLines << "\n";
        std::cout << "replay_keys       " << replayKeys.size() << "\n";
        std::cout << "tx_finalized_wal  " << txFinalized << "\n";
        std::cout << "duplicate_index   " << duplicateIndex << "\n";
        std::cout << "invalid_bitmaps   " << invalidBitmap << "\n";
        const bool pass = duplicateIndex == 0u && invalidBitmap == 0u;
        std::cout << "status            " << (pass ? "PASS" : "FAIL") << "\n";
        return pass ? 0 : 2;
    } catch (const std::exception& e) {
        std::cerr << "novareplay error: " << e.what() << "\n";
        return 1;
    }
}
