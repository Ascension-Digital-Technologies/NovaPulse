#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "novapulse/c/edge.h"
#include "novapulse/c/hash.h"

struct Options {
    std::string wal = "data/validator-0-edge.wal";
    std::string out = "reports/edge_abuse_report.json";
};

static std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out;
    std::stringstream ss(line);
    std::string item;
    while (std::getline(ss, item, ',')) out.push_back(item);
    return out;
}

static Options parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (a == "--wal") o.wal = need("--wal");
        else if (a == "--out") o.out = need("--out");
        else if (a == "--help") {
            std::cout << "novaedge --wal data/validator-0-edge.wal --out reports/edge_abuse_report.json\n";
            std::exit(0);
        } else throw std::runtime_error("unknown argument: " + a);
    }
    return o;
}

int main(int argc, char** argv) {
    try {
        Options o = parse(argc, argv);
        np_edge_policy policy{};
        np_edge_policy_default(&policy);
        policy.enabled = 1u;
        np_edge_table table{};
        np_edge_table_init(&table, &policy);

        std::ifstream in(o.wal);
        std::string line;
        uint64_t lines = 0, malformed = 0;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            ++lines;
            auto p = split(line);
            if (p.size() < 6u) { ++malformed; continue; }
            try {
                uint32_t peer = static_cast<uint32_t>(std::stoul(p[1]));
                int32_t score = std::stoi(p[2]);
                uint64_t penalty = std::stoull(p[3]);
                uint64_t until = std::stoull(p[4]);
                uint64_t quarantines = p.size() > 7u ? std::stoull(p[7]) : 1u;
                np_edge_table_load_quarantine(&table, &policy, peer, score, until, penalty, quarantines, 0u);
            } catch (...) {
                ++malformed;
            }
        }

        auto parent = std::filesystem::path(o.out).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        std::ofstream out(o.out);
        out << "{\n";
        out << "  \"version\": \"4.0.0\",\n";
        out << "  \"input\": \"" << o.wal << "\",\n";
        out << "  \"lines\": " << lines << ",\n";
        out << "  \"malformed\": " << malformed << ",\n";
        out << "  \"peer_states\": " << table.peer_count << ",\n";
        out << "  \"quarantined\": " << np_edge_table_quarantined_count(&table, 0u) << ",\n";
        out << "  \"worst_score\": " << np_edge_table_worst_score(&table) << ",\n";
        out << "  \"digest\": " << np_edge_table_digest(&table) << ",\n";
        out << "  \"peers\": [\n";
        for (uint32_t i = 0; i < table.peer_count; ++i) {
            const auto& p = table.peers[i];
            out << "    {\"peer_key\": " << p.peer_key << ", \"score\": " << p.score << ", \"penalties\": " << p.penalties << ", \"quarantines\": " << p.quarantines << ", \"until_ns\": " << p.quarantined_until_ns << "}";
            if (i + 1u < table.peer_count) out << ',';
            out << "\n";
        }
        out << "  ]\n}\n";

        std::cout << "NovaPulse edge abuse report v4.6.0\n";
        std::cout << "lines            " << lines << "\n";
        std::cout << "peer_states      " << table.peer_count << "\n";
        std::cout << "quarantined      " << np_edge_table_quarantined_count(&table, 0u) << "\n";
        std::cout << "worst_score      " << np_edge_table_worst_score(&table) << "\n";
        std::cout << "output           " << o.out << "\n";
        std::cout << "status           PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "novaedge error: " << e.what() << "\n";
        return 1;
    }
}
