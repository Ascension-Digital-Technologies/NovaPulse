#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {
uint64_t ExtractUnsigned(const std::string& text, const std::string& key) {
    const std::regex re("\\\"" + key + "\\\"\\s*:\\s*([0-9]+)");
    std::smatch match;
    if (std::regex_search(text, match, re)) return static_cast<uint64_t>(std::stoull(match[1].str()));
    return 0;
}
std::string Slurp(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open " + path);
    std::ostringstream ss; ss << in.rdbuf(); return ss.str();
}
}

int main(int argc, char** argv) {
    try {
        std::string outPath;
        uint64_t maxAllowedLag = 1000000;
        std::vector<std::string> inputs;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--out") {
                if (i + 1 >= argc) throw std::runtime_error("missing --out value");
                outPath = argv[++i];
            } else if (arg == "--max-lag") {
                if (i + 1 >= argc) throw std::runtime_error("missing --max-lag value");
                maxAllowedLag = std::stoull(argv[++i]);
            } else if (arg == "--help") {
                std::cout << "novasoakreport [--out reports/soak_summary.json] [--max-lag N] reports/node0.json reports/node1.json ...\n";
                return 0;
            } else inputs.push_back(arg);
        }
        if (inputs.empty()) throw std::runtime_error("no input metrics json files provided");
        uint64_t nodes = 0, finalized = 0, executed = 0, certs = 0, badFrames = 0, repairReq = 0, repairResp = 0;
        uint64_t invalidCerts = 0, invalidSignatures = 0, checkpointInvalid = 0, checkpoints = 0, peerQuarantined = 0;
        uint64_t minFinalized = UINT64_MAX, maxFinalized = 0, maxLag = 0, metricsHttpRequests = 0;
        for (const auto& path : inputs) {
            const std::string text = Slurp(path);
            ++nodes;
            const uint64_t nodeFinalized = ExtractUnsigned(text, "tx_finalized");
            const uint64_t nodeExecuted = ExtractUnsigned(text, "tx_executed");
            finalized += nodeFinalized;
            executed += nodeExecuted;
            certs += ExtractUnsigned(text, "certificates");
            badFrames += ExtractUnsigned(text, "peer_bad_frames");
            repairReq += ExtractUnsigned(text, "repair_requests") + ExtractUnsigned(text, "cert_repair_requests");
            repairResp += ExtractUnsigned(text, "repair_responses");
            invalidCerts += ExtractUnsigned(text, "invalid_certs");
            invalidSignatures += ExtractUnsigned(text, "invalid_signatures");
            checkpointInvalid += ExtractUnsigned(text, "checkpoint_invalid");
            checkpoints += ExtractUnsigned(text, "checkpoints");
            peerQuarantined += ExtractUnsigned(text, "peer_quarantined");
            metricsHttpRequests += ExtractUnsigned(text, "metrics_http_requests");
            if (nodeFinalized < minFinalized) minFinalized = nodeFinalized;
            if (nodeFinalized > maxFinalized) maxFinalized = nodeFinalized;
            if (nodeFinalized > nodeExecuted && nodeFinalized - nodeExecuted > maxLag) maxLag = nodeFinalized - nodeExecuted;
        }
        if (minFinalized == UINT64_MAX) minFinalized = 0;
        const uint64_t convergenceGap = maxFinalized - minFinalized;
        const bool pass = nodes > 0 && convergenceGap == 0 && maxLag <= maxAllowedLag && checkpointInvalid == 0;
        std::ostringstream body;
        body << "{\n";
        body << "  \"version\": \"4.0.0\",\n";
        body << "  \"nodes\": " << nodes << ",\n";
        body << "  \"tx_finalized_total\": " << finalized << ",\n";
        body << "  \"tx_executed_total\": " << executed << ",\n";
        body << "  \"certificates_total\": " << certs << ",\n";
        body << "  \"min_node_finalized\": " << minFinalized << ",\n";
        body << "  \"max_node_finalized\": " << maxFinalized << ",\n";
        body << "  \"convergence_gap\": " << convergenceGap << ",\n";
        body << "  \"max_execution_lag\": " << maxLag << ",\n";
        body << "  \"peer_bad_frames_total\": " << badFrames << ",\n";
        body << "  \"peer_quarantined_total\": " << peerQuarantined << ",\n";
        body << "  \"invalid_certs_total\": " << invalidCerts << ",\n";
        body << "  \"invalid_signatures_total\": " << invalidSignatures << ",\n";
        body << "  \"checkpoint_invalid_total\": " << checkpointInvalid << ",\n";
        body << "  \"checkpoints_total\": " << checkpoints << ",\n";
        body << "  \"repair_requests_total\": " << repairReq << ",\n";
        body << "  \"repair_responses_total\": " << repairResp << ",\n";
        body << "  \"metrics_http_requests_total\": " << metricsHttpRequests << ",\n";
        body << "  \"status\": \"" << (pass ? "PASS" : "PARTIAL") << "\"\n";
        body << "}\n";
        if (!outPath.empty()) {
            const auto parent = std::filesystem::path(outPath).parent_path();
            if (!parent.empty()) std::filesystem::create_directories(parent);
            std::ofstream out(outPath, std::ios::trunc); out << body.str();
        }
        std::cout << "NovaPulse soak report v4.6.0\n";
        std::cout << body.str();
        return pass ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "novasoakreport error: " << error.what() << "\n";
        return 1;
    }
}
