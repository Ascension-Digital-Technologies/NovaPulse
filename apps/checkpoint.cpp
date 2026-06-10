#include "novapulse/c/checkpoint.h"
#include "novapulse/c/hash.h"
#include "novapulse/c/state.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <string>
#include <vector>

namespace {
struct Options {
    std::string walDir = "data";
    uint16_t validator = 0;
    uint16_t validators = 4;
    uint16_t faults = 1;
    uint32_t lanes = 6;
    uint64_t epoch = 1;
    uint64_t interval = 10;
    std::string out = "reports/checkpoints.txt";
};

struct CertRec { uint64_t lane; uint64_t batch; uint64_t tx; uint64_t digestLow; uint64_t digestHigh; uint64_t cell; };
struct DeltaRec { np_state_delta delta; };

std::vector<std::string> Split(const std::string& line, char sep) {
    std::vector<std::string> out;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, sep)) out.push_back(item);
    return out;
}

Options Parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--wal-dir") o.walDir = need("--wal-dir");
        else if (arg == "--validator") o.validator = static_cast<uint16_t>(std::stoul(need("--validator")));
        else if (arg == "--validators") o.validators = static_cast<uint16_t>(std::stoul(need("--validators")));
        else if (arg == "--faults") o.faults = static_cast<uint16_t>(std::stoul(need("--faults")));
        else if (arg == "--lanes") o.lanes = static_cast<uint32_t>(std::stoul(need("--lanes")));
        else if (arg == "--epoch") o.epoch = std::stoull(need("--epoch"));
        else if (arg == "--interval") o.interval = std::max<uint64_t>(1, std::stoull(need("--interval")));
        else if (arg == "--out") o.out = need("--out");
        else if (arg == "--help") {
            std::cout << "novacheckpoint --wal-dir data --validator 0 --interval 10 --out reports/checkpoints.txt\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown argument: " + arg);
    }
    o.lanes = std::clamp<uint32_t>(o.lanes, 1u, NP_STATE_MAX_LANES);
    return o;
}

uint64_t FullSignerBitmap(uint16_t validators) {
    if (validators >= 64) return ~0ull;
    return (1ull << validators) - 1ull;
}
}

int main(int argc, char** argv) {
    try {
        Options o = Parse(argc, argv);
        const std::string prefix = o.walDir + "/validator-" + std::to_string(o.validator) + "-";
        std::array<np_state_lane, NP_STATE_MAX_LANES> lanes{};
        for (uint32_t i = 0; i < o.lanes; ++i) np_state_lane_init(&lanes[i]);

        std::ifstream certs(prefix + "certs.wal");
        std::string line;
        std::vector<CertRec> certVec;
        uint64_t maxBatch = 0;
        while (std::getline(certs, line)) {
            if (line.empty()) continue;
            auto p = Split(line, ',');
            if (p.size() < 7) continue;
            CertRec r{};
            r.lane = std::stoull(p[0]);
            r.batch = std::stoull(p[1]);
            r.tx = std::stoull(p[2]);
            r.digestLow = std::stoull(p[4]);
            r.digestHigh = std::stoull(p[5]);
            r.cell = std::stoull(p[6]);
            certVec.push_back(r);
            maxBatch = std::max(maxBatch, r.batch);
        }
        std::sort(certVec.begin(), certVec.end(), [](const CertRec& a, const CertRec& b){ return std::tie(a.batch,a.lane,a.cell) < std::tie(b.batch,b.lane,b.cell); });
        uint64_t certRootLow = 0xC3A5C85C97CB3127ull;
        uint64_t certRootHigh = 0xB492B66FBE98F273ull;
        for (const auto& r : certVec) {
            certRootLow = np_mix64(certRootLow ^ r.batch ^ (r.lane << 32u) ^ r.cell);
            certRootHigh = np_mix64(certRootHigh ^ r.tx ^ r.digestLow ^ r.digestHigh);
        }
        const uint64_t certLines = static_cast<uint64_t>(certVec.size());

        std::ifstream deltas(prefix + "state-deltas.wal");
        std::vector<DeltaRec> deltaVec;
        while (std::getline(deltas, line)) {
            if (line.empty()) continue;
            auto p = Split(line, ',');
            if (p.size() < 8) continue;
            np_state_delta d{};
            d.lane = static_cast<uint16_t>(std::stoul(p[0]));
            if (d.lane >= o.lanes) continue;
            d.batch = std::stoull(p[1]);
            d.tx_count = std::stoull(p[2]);
            d.cell = std::stoull(p[3]);
            d.digest_low = std::stoull(p[4]);
            d.digest_high = std::stoull(p[5]);
            d.op = static_cast<uint16_t>(std::stoul(p[6]));
            d.flags = static_cast<uint32_t>(std::stoul(p[7]));
            deltaVec.push_back({d});
        }
        std::sort(deltaVec.begin(), deltaVec.end(), [](const DeltaRec& a, const DeltaRec& b){ return std::tie(a.delta.batch,a.delta.lane,a.delta.cell) < std::tie(b.delta.batch,b.delta.lane,b.delta.cell); });
        const uint64_t deltaLines = static_cast<uint64_t>(deltaVec.size());
        uint64_t seq = 0;
        uint64_t fromBatch = 1;
        std::vector<np_checkpoint_record> checkpoints;
        for (const auto& rec : deltaVec) {
            const np_state_delta& d = rec.delta;
            np_state_apply_delta(&lanes[d.lane], &d);
            if (d.batch % o.interval == 0) {
                np_state_checkpoint state{};
                np_state_checkpoint_build(lanes.data(), o.lanes, ++seq, &state);
                np_checkpoint_record record{};
                np_checkpoint_record_build(o.epoch, seq, fromBatch, d.batch, &state, certRootLow, certRootHigh, FullSignerBitmap(o.validators), &record);
                checkpoints.push_back(record);
                fromBatch = d.batch + 1;
            }
        }
        if (checkpoints.empty() && deltaLines > 0) {
            np_state_checkpoint state{};
            np_state_checkpoint_build(lanes.data(), o.lanes, ++seq, &state);
            np_checkpoint_record record{};
            np_checkpoint_record_build(o.epoch, seq, fromBatch, maxBatch, &state, certRootLow, certRootHigh, FullSignerBitmap(o.validators), &record);
            checkpoints.push_back(record);
        }

        auto parent = std::filesystem::path(o.out).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        std::ofstream out(o.out);
        out << "version=4.6.0\nvalidator=" << o.validator << "\nvalidators=" << o.validators << "\nfaults=" << o.faults
            << "\ninterval=" << o.interval << "\ncerts_seen=" << certLines << "\ndeltas_seen=" << deltaLines
            << "\ncheckpoints=" << checkpoints.size() << "\n";
        for (const auto& cp : checkpoints) {
            out << "CheckpointCertificate," << cp.sequence << ',' << cp.from_batch << ',' << cp.to_batch << ','
                << cp.state_root_low << ',' << cp.state_root_high << ',' << cp.cert_root_low << ',' << cp.cert_root_high << ','
                << cp.checkpoint_root_low << ',' << cp.checkpoint_root_high << ',' << cp.signer_bitmap << '\n';
        }

        bool ok = true;
        for (const auto& cp : checkpoints) {
            if (cp.checkpoint_root_low != np_checkpoint_root_low(&cp) || cp.checkpoint_root_high != np_checkpoint_root_high(&cp)) ok = false;
        }
        std::cout << "NovaPulse checkpoint builder v4.6.0\n";
        std::cout << "validator        " << o.validator << "\n";
        std::cout << "certs_seen       " << certLines << "\n";
        std::cout << "deltas_seen      " << deltaLines << "\n";
        std::cout << "checkpoints      " << checkpoints.size() << "\n";
        std::cout << "output           " << o.out << "\n";
        std::cout << "status           " << (ok ? "PASS" : "FAIL") << "\n";
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "novacheckpoint error: " << e.what() << "\n";
        return 1;
    }
}
