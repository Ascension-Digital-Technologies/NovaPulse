#include <algorithm>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {
std::string Trim(std::string text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r' || text.front() == '\n')) text.erase(text.begin());
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n')) text.pop_back();
    return text;
}

void ReadPeerFile(const std::string& path, std::set<std::string>& peers) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("could not open peer input: " + path);
    std::string line;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = Trim(line.substr(0, eq));
        const std::string value = Trim(line.substr(eq + 1));
        if ((key == "peer" || key == "bootstrap") && !value.empty()) peers.insert(value);
    }
}
}

int main(int argc, char** argv) {
    try {
        std::vector<std::string> inputs;
        std::string outPath;
        std::string advertise;
        std::set<std::string> peers;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            auto need = [&](const char* name) -> std::string {
                if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
                return argv[++i];
            };
            if (arg == "--in") inputs.push_back(need("--in"));
            else if (arg == "--out") outPath = need("--out");
            else if (arg == "--peer" || arg == "--bootstrap") peers.insert(need(arg.c_str()));
            else if (arg == "--advertise") advertise = need("--advertise");
            else if (arg == "--help") {
                std::cout << "novapeers --in node0.discovered --out node0.peers [--advertise host:port] [--peer host:port]\n";
                return 0;
            } else throw std::invalid_argument("unknown argument: " + arg);
        }
        for (const std::string& input : inputs) ReadPeerFile(input, peers);
        if (outPath.empty()) throw std::invalid_argument("--out is required");
        std::ofstream out(outPath);
        if (!out) throw std::runtime_error("could not open output: " + outPath);
        out << "# NovaPulse v3.0 discovered peer export\n";
        if (!advertise.empty()) out << "advertised_address=" << advertise << "\n";
        out << "peer_exchange=true\n";
        for (const std::string& peer : peers) out << "peer=" << peer << "\n";
        std::cout << "NovaPulse peer export v4.6.0\n";
        std::cout << "peers      " << peers.size() << "\n";
        std::cout << "output     " << outPath << "\n";
        std::cout << "status     PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "novapeers error: " << e.what() << "\n";
        return 1;
    }
}
