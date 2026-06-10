#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

struct Options {
    std::string walDir = "data";
    uint16_t validator = 0;
    std::string out = "";
};

std::vector<std::string> SplitCsv(const std::string& line) {
    std::vector<std::string> out;
    std::string part;
    std::istringstream in(line);
    while (std::getline(in, part, ',')) out.push_back(part);
    return out;
}

Options Parse(int argc, char** argv) {
    Options options{};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--wal-dir") options.walDir = need("--wal-dir");
        else if (arg == "--validator") options.validator = static_cast<uint16_t>(std::stoul(need("--validator")));
        else if (arg == "--out") options.out = need("--out");
        else if (arg == "--help") {
            std::cout << "novasnapshot --wal-dir data --validator 0 --out data/validator-0-snapshot.txt\n";
            std::exit(0);
        } else throw std::runtime_error("unknown argument: " + arg);
    }
    if (options.out.empty()) options.out = options.walDir + "/validator-" + std::to_string(options.validator) + "-snapshot.txt";
    return options;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Options options = Parse(argc, argv);
        const std::string prefix = options.walDir + "/validator-" + std::to_string(options.validator) + "-";
        std::unordered_set<std::string> keys;
        uint64_t duplicateKeys = 0;
        uint64_t certIndexLines = 0;
        uint64_t certLines = 0;
        uint64_t recoveryCertLines = 0;
        uint64_t evidenceLines = 0;
        uint64_t txFinalized = 0;
        uint64_t maxBatch = 0;
        {
            std::ifstream in(prefix + "cert-index.wal");
            std::string line;
            while (std::getline(in, line)) {
                if (line.empty()) continue;
                ++certIndexLines;
                const auto parts = SplitCsv(line);
                if (!parts.empty()) {
                    if (!keys.insert(parts[0]).second) ++duplicateKeys;
                }
            }
        }
        {
            std::ifstream in(prefix + "certs.wal");
            std::string line;
            while (std::getline(in, line)) {
                if (line.empty()) continue;
                ++certLines;
                const auto parts = SplitCsv(line);
                if (parts.size() >= 3u) txFinalized += std::stoull(parts[2]);
                if (parts.size() >= 2u) maxBatch = std::max<uint64_t>(maxBatch, std::stoull(parts[1]));
            }
        }
        {
            std::ifstream in(prefix + "recovery-certs.wal");
            std::string line;
            while (std::getline(in, line)) if (!line.empty()) ++recoveryCertLines;
        }
        {
            std::ifstream in(prefix + "evidence.wal");
            std::string line;
            while (std::getline(in, line)) if (!line.empty()) ++evidenceLines;
        }
        const auto parent = std::filesystem::path(options.out).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        std::ofstream out(options.out, std::ios::trunc);
        if (!out) throw std::runtime_error("could not write snapshot: " + options.out);
        out << "version=4.6.0\n";
        out << "validator=" << options.validator << "\n";
        out << "certs=" << certLines << "\n";
        out << "cert_index=" << certIndexLines << "\n";
        out << "unique_keys=" << keys.size() << "\n";
        out << "duplicate_keys=" << duplicateKeys << "\n";
        out << "tx_finalized=" << txFinalized << "\n";
        out << "max_batch=" << maxBatch << "\n";
        out << "recovery_certs=" << recoveryCertLines << "\n";
        out << "evidence=" << evidenceLines << "\n";
        for (const auto& key : keys) out << "key=" << key << "\n";
        std::cout << "NovaPulse snapshot v4.6.0\n";
        std::cout << "wal_dir          " << options.walDir << "\n";
        std::cout << "validator        " << options.validator << "\n";
        std::cout << "certs            " << certLines << "\n";
        std::cout << "unique_keys      " << keys.size() << "\n";
        std::cout << "tx_finalized     " << txFinalized << "\n";
        std::cout << "recovery_certs   " << recoveryCertLines << "\n";
        std::cout << "evidence         " << evidenceLines << "\n";
        std::cout << "output           " << options.out << "\n";
        std::cout << "status           PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "novasnapshot error: " << error.what() << "\n";
        return 1;
    }
}
