#include "novapulse/c/crypto.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Config {
    std::filesystem::path outDir = "keys";
    unsigned validators = 4;
    unsigned faults = 1;
    unsigned network = 1;
};

Config ParseArgs(int argc, char** argv) {
    Config config{};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--out") config.outDir = need("--out");
        else if (arg == "--validators") config.validators = static_cast<unsigned>(std::stoul(need("--validators")));
        else if (arg == "--faults") config.faults = static_cast<unsigned>(std::stoul(need("--faults")));
        else if (arg == "--network") config.network = static_cast<unsigned>(std::stoul(need("--network")));
        else if (arg == "--help") {
            std::cout << "novakeygen [--out keys] [--validators 4] [--faults 1] [--network 1]\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("unknown argument: " + arg);
        }
    }
    if (config.validators == 0 || config.validators > 63) throw std::invalid_argument("validators must be 1..63");
    if (config.validators < 3u * config.faults + 1u) throw std::invalid_argument("validators must satisfy n >= 3f + 1");
    return config;
}

std::string Hex(const uint8_t* bytes, uint32_t n) {
    std::string out(n * 2u + 1u, '\0');
    if (!np_crypto_hex_encode(bytes, n, out.data(), static_cast<uint32_t>(out.size()))) throw std::runtime_error("hex encode failed");
    out.pop_back();
    return out;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Config config = ParseArgs(argc, argv);
        std::filesystem::create_directories(config.outDir);
        std::vector<np_keypair> keys(config.validators);
        for (unsigned i = 0; i < config.validators; ++i) {
            if (!np_crypto_generate_keypair(&keys[i])) throw std::runtime_error("key generation failed");
            const auto keyPath = config.outDir / ("validator-" + std::to_string(i) + ".key");
            std::ofstream key(keyPath);
            key << "id=" << i << "\n";
            key << "backend=" << np_crypto_backend() << "\n";
            key << "public=" << Hex(keys[i].public_key.bytes, NP_PUBLIC_KEY_BYTES) << "\n";
            key << "private=" << Hex(keys[i].private_key.bytes, NP_PRIVATE_KEY_BYTES) << "\n";
        }
        const auto genesisPath = config.outDir / "genesis.txt";
        std::ofstream genesis(genesisPath);
        genesis << "network=" << config.network << "\n";
        genesis << "validators=" << config.validators << "\n";
        genesis << "faults=" << config.faults << "\n";
        genesis << "backend=" << np_crypto_backend() << "\n";
        for (unsigned i = 0; i < config.validators; ++i) {
            genesis << "validator=" << i << ':' << Hex(keys[i].public_key.bytes, NP_PUBLIC_KEY_BYTES) << "\n";
        }
        std::cout << "NovaPulse keygen v4.6.0\n";
        std::cout << "backend           " << np_crypto_backend() << "\n";
        std::cout << "validators        " << config.validators << "\n";
        std::cout << "faults            " << config.faults << "\n";
        std::cout << "out_dir           " << config.outDir.string() << "\n";
        std::cout << "genesis           " << genesisPath.string() << "\n";
        std::cout << "status            PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "novakeygen error: " << error.what() << "\n";
        return 1;
    }
}
