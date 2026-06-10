#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {
struct Options {
    std::string out = "reports/failure_matrix_summary.json";
    std::vector<std::string> inputs;
};

std::string Slurp(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

uint64_t ExtractUnsigned(const std::string& text, const std::string& key) {
    const std::regex re("\\\"" + key + "\\\"\\s*:\\s*([0-9]+)");
    std::smatch match;
    if (std::regex_search(text, match, re)) return static_cast<uint64_t>(std::stoull(match[1].str()));
    return 0;
}

std::string ExtractStatus(const std::string& text) {
    const std::regex re("\\\"status\\\"\\s*:\\s*\\\"([^\\\"]+)\\\"");
    std::smatch match;
    if (std::regex_search(text, match, re)) return match[1].str();
    return "UNKNOWN";
}

Options Parse(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--out") {
            if (i + 1 >= argc) throw std::runtime_error("missing --out value");
            o.out = argv[++i];
        } else if (arg == "--help") {
            std::cout << "novafailurematrix [--out reports/failure_matrix_summary.json] reports/*.json\n";
            std::exit(0);
        } else {
            o.inputs.push_back(arg);
        }
    }
    if (o.inputs.empty()) throw std::runtime_error("no JSON reports provided");
    return o;
}
}

int main(int argc, char** argv) {
    try {
        const Options o = Parse(argc, argv);
        uint64_t reports = 0;
        uint64_t pass = 0;
        uint64_t partial = 0;
        uint64_t fail = 0;
        uint64_t tx_sent = 0;
        uint64_t tx_finalized = 0;
        uint64_t bad_frames = 0;
        uint64_t invalid_certs = 0;
        uint64_t invalid_sigs = 0;
        uint64_t checkpoint_invalid = 0;
        uint64_t repair_requests = 0;
        uint64_t repair_responses = 0;
        uint64_t max_lag = 0;

        for (const auto& path : o.inputs) {
            const std::string text = Slurp(path);
            ++reports;
            const std::string status = ExtractStatus(text);
            if (status == "PASS" || status == "RUNNING") ++pass;
            else if (status == "PARTIAL") ++partial;
            else ++fail;
            tx_sent += ExtractUnsigned(text, "tx_sent");
            tx_finalized += ExtractUnsigned(text, "tx_finalized") + ExtractUnsigned(text, "tx_finalized_total");
            const uint64_t finalized = ExtractUnsigned(text, "tx_finalized");
            const uint64_t executed = ExtractUnsigned(text, "tx_executed");
            if (finalized > executed && finalized - executed > max_lag) max_lag = finalized - executed;
            bad_frames += ExtractUnsigned(text, "peer_bad_frames") + ExtractUnsigned(text, "peer_bad_frames_total");
            invalid_certs += ExtractUnsigned(text, "invalid_certs");
            invalid_sigs += ExtractUnsigned(text, "invalid_signatures");
            checkpoint_invalid += ExtractUnsigned(text, "checkpoint_invalid");
            repair_requests += ExtractUnsigned(text, "repair_requests") + ExtractUnsigned(text, "repair_requests_total") + ExtractUnsigned(text, "cert_repair_requests");
            repair_responses += ExtractUnsigned(text, "repair_responses") + ExtractUnsigned(text, "repair_responses_total");
        }

        const bool ok = fail == 0 && reports > 0;
        std::ostringstream body;
        body << "{\n";
        body << "  \"version\": \"4.0.0\",\n";
        body << "  \"reports\": " << reports << ",\n";
        body << "  \"pass\": " << pass << ",\n";
        body << "  \"partial\": " << partial << ",\n";
        body << "  \"fail\": " << fail << ",\n";
        body << "  \"tx_sent_total\": " << tx_sent << ",\n";
        body << "  \"tx_finalized_total\": " << tx_finalized << ",\n";
        body << "  \"max_execution_lag\": " << max_lag << ",\n";
        body << "  \"peer_bad_frames_total\": " << bad_frames << ",\n";
        body << "  \"invalid_certs_total\": " << invalid_certs << ",\n";
        body << "  \"invalid_signatures_total\": " << invalid_sigs << ",\n";
        body << "  \"checkpoint_invalid_total\": " << checkpoint_invalid << ",\n";
        body << "  \"repair_requests_total\": " << repair_requests << ",\n";
        body << "  \"repair_responses_total\": " << repair_responses << ",\n";
        body << "  \"status\": \"" << (ok ? "PASS" : "FAIL") << "\"\n";
        body << "}\n";

        const auto parent = std::filesystem::path(o.out).parent_path();
        if (!parent.empty()) std::filesystem::create_directories(parent);
        std::ofstream out(o.out, std::ios::trunc);
        out << body.str();
        std::cout << "NovaPulse failure matrix v4.6.0\n";
        std::cout << body.str();
        return ok ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "novafailurematrix error: " << error.what() << "\n";
        return 1;
    }
}
