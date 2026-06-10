#include "novapulse/c/frame.h"
#include "novapulse/c/hash.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static constexpr SocketHandle InvalidSocket = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle InvalidSocket = -1;
#endif

namespace {

constexpr uint32_t MaxPayload = 128u;

struct Endpoint {
    std::string host;
    uint16_t port = 0;
    sockaddr_in addr{};
};

struct Config {
    std::vector<Endpoint> targets;
    Endpoint listen;
    bool listenExplicit = false;
    uint64_t tx = 100000;
    uint64_t batch = 100;
    uint64_t pauseUs = 1000;
    uint16_t lanes = 1;
    bool hotLane = false;
    bool hotCell = false;
    bool fixedPulse = false;
    uint64_t corruptEvery = 0;
    uint64_t yellowEvery = 0;
    uint64_t redEvery = 0;
    uint64_t receiptTimeoutMs = 5000;
    std::string reportJson;
    std::string reportCsv;
};

struct TxPayload {
    uint64_t batch;
    uint64_t txCount;
    uint64_t clientSendNs;
    uint64_t cell;
    uint64_t payloadRoot;
    uint32_t txClass;
    uint32_t reserved;
};

struct CertPayload {
    uint64_t batch;
    uint64_t txCount;
    uint64_t clientSendNs;
    uint64_t finalizedNs;
    uint64_t signers;
    uint64_t digestLow;
    uint64_t digestHigh;
    uint64_t cell;
    uint32_t reason;
    uint16_t proofVersion;
    uint16_t proofKind;
    uint8_t aggregateTag[32];
};

uint64_t NowNs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

Endpoint ParseEndpoint(const std::string& text) {
    const std::size_t colon = text.rfind(':');
    if (colon == std::string::npos) throw std::invalid_argument("endpoint must be host:port: " + text);
    Endpoint endpoint{};
    endpoint.host = text.substr(0, colon);
    endpoint.port = static_cast<uint16_t>(std::stoul(text.substr(colon + 1)));
    endpoint.addr.sin_family = AF_INET;
    endpoint.addr.sin_port = htons(endpoint.port);
    if (inet_pton(AF_INET, endpoint.host.c_str(), &endpoint.addr.sin_addr) != 1) throw std::invalid_argument("only IPv4 endpoints are supported: " + text);
    return endpoint;
}

Config ParseArgs(int argc, char** argv) {
    Config config{};
    config.listen = ParseEndpoint("127.0.0.1:9100");
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) throw std::invalid_argument(std::string("missing value for ") + name);
            return argv[++i];
        };
        if (arg == "--target") config.targets.push_back(ParseEndpoint(need("--target")));
        else if (arg == "--listen") { config.listen = ParseEndpoint(need("--listen")); config.listenExplicit = true; }
        else if (arg == "--tx") config.tx = std::stoull(need("--tx"));
        else if (arg == "--batch") config.batch = std::max<uint64_t>(1u, std::stoull(need("--batch")));
        else if (arg == "--pause-us") config.pauseUs = std::stoull(need("--pause-us"));
        else if (arg == "--lanes") config.lanes = static_cast<uint16_t>(std::max<unsigned long>(1u, std::stoul(need("--lanes"))));
        else if (arg == "--hot-lane") config.hotLane = true;
        else if (arg == "--hot-cell") config.hotCell = true;
        else if (arg == "--fixed-pulse") config.fixedPulse = true;
        else if (arg == "--corrupt-every") config.corruptEvery = std::stoull(need("--corrupt-every"));
        else if (arg == "--yellow-every") config.yellowEvery = std::stoull(need("--yellow-every"));
        else if (arg == "--red-every") config.redEvery = std::stoull(need("--red-every"));
        else if (arg == "--receipt-timeout-ms") config.receiptTimeoutMs = std::stoull(need("--receipt-timeout-ms"));
        else if (arg == "--report-json") config.reportJson = need("--report-json");
        else if (arg == "--report-csv") config.reportCsv = need("--report-csv");
        else if (arg == "--help") {
            std::cout << "novaflood --target 127.0.0.1:9000 [--target ...] --listen 127.0.0.1:9100\n"
                      << "          [--tx 100000] [--batch 100] [--pause-us 1000] [--lanes N]\n"
                      << "          [--hot-lane] [--hot-cell] [--fixed-pulse] [--corrupt-every N]\n"
                      << "          [--yellow-every N] [--red-every N] [--receipt-timeout-ms N]\n"
                      << "          [--report-json path] [--report-csv path]\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown argument: " + arg);
    }
    if (config.targets.empty()) config.targets.push_back(ParseEndpoint("127.0.0.1:9000"));
    return config;
}

void StartupSockets() {
#ifdef _WIN32
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) throw std::runtime_error("WSAStartup failed");
#endif
}
void CleanupSockets() {
#ifdef _WIN32
    WSACleanup();
#endif
}
void CloseSocket(SocketHandle sock) {
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}
void SetNonBlocking(SocketHandle sock) {
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);
#else
    const int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif
}

SocketHandle OpenSendSocket() {
    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == InvalidSocket) throw std::runtime_error("send socket failed");
    return sock;
}

SocketHandle OpenListenSocket(const Endpoint& listen) {
    SocketHandle sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == InvalidSocket) throw std::runtime_error("listen socket failed");
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
    if (::bind(sock, reinterpret_cast<const sockaddr*>(&listen.addr), sizeof(listen.addr)) != 0) {
        CloseSocket(sock);
        throw std::runtime_error("receipt bind failed");
    }
    SetNonBlocking(sock);
    return sock;
}

uint64_t PayloadRootFor(uint64_t batch, uint64_t txCount, uint64_t cell, uint32_t txClass) {
    const uint64_t words[5] = {batch, txCount, cell, static_cast<uint64_t>(txClass), UINT64_C(0x44415441524f4f54)};
    return np_hash_words(words, 5u).word[0];
}

np_hash256 DigestFor(const TxPayload& payload, uint16_t lane) {
    const uint64_t words[8] = {payload.batch, payload.txCount, lane, payload.cell, payload.payloadRoot,
                               static_cast<uint64_t>(payload.txClass), payload.clientSendNs, UINT64_C(0x4e6f766150756c73)};
    return np_hash_words(words, 8u);
}

np_hash256 DigestForCert(const CertPayload& payload, uint16_t lane) {
    const uint64_t words[8] = {payload.batch, payload.txCount, lane, payload.cell, payload.signers,
                               payload.digestLow, payload.digestHigh, UINT64_C(0x43455254494c4f43)};
    return np_hash_words(words, 8u);
}

uint64_t Percentile(std::vector<uint64_t> values, double pct) {
    if (values.empty()) return 0;
    std::sort(values.begin(), values.end());
    const std::size_t idx = std::min<std::size_t>(values.size() - 1u, static_cast<std::size_t>((pct / 100.0) * static_cast<double>(values.size() - 1u)));
    return values[idx];
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Config config = ParseArgs(argc, argv);
        StartupSockets();
        SocketHandle sendSock = OpenSendSocket();
        SocketHandle listenSock = OpenListenSocket(config.listen);

        uint64_t sentTx = 0;
        uint64_t sentPackets = 0;
        uint64_t batchId = 1;
        uint64_t corruptPackets = 0;
        uint64_t yellowPackets = 0;
        uint64_t redPackets = 0;
        const uint64_t expectedBatches = (config.tx + config.batch - 1u) / config.batch;
        const auto start = std::chrono::steady_clock::now();

        while (sentTx < config.tx) {
            const uint64_t txCount = std::min<uint64_t>(config.batch, config.tx - sentTx);
            const uint16_t lane = config.hotLane ? 0u : static_cast<uint16_t>((batchId - 1u) % config.lanes);
            uint32_t txClass = 0u;
            if (config.yellowEvery != 0u && (batchId % config.yellowEvery) == 0u) { txClass = 1u; ++yellowPackets; }
            if (config.redEvery != 0u && (batchId % config.redEvery) == 0u) { txClass = 2u; ++redPackets; }
            const uint64_t cell = config.hotCell ? UINT64_C(7) : np_mix64(batchId ^ (static_cast<uint64_t>(lane) << 32u));
            TxPayload payload{};
            payload.batch = batchId;
            payload.txCount = txCount;
            payload.clientSendNs = NowNs();
            payload.cell = cell;
            payload.txClass = txClass;
            payload.payloadRoot = PayloadRootFor(payload.batch, payload.txCount, payload.cell, payload.txClass);
            if (config.corruptEvery != 0u && (batchId % config.corruptEvery) == 0u) {
                payload.payloadRoot ^= UINT64_C(0x5151515151515151);
                ++corruptPackets;
            }

            np_hash256 digest = DigestFor(payload, lane);
            np_frame_header header{};
            np_frame_header_init(&header, NP_FRAME_TX_BATCH);
            header.network = 1u;
            header.epoch = 1u;
            header.pulse = config.fixedPulse ? 1u : batchId;
            header.lane = lane;
            header.flags = 0xffffu;
            header.payload_size = sizeof(TxPayload);
            header.digest_low = digest.word[0];
            header.digest_high = digest.word[1];

            uint8_t packet[NP_FRAME_HEADER_WIRE_SIZE + sizeof(TxPayload)];
            if (!np_frame_encode_header(&header, packet, static_cast<uint32_t>(sizeof(packet)))) throw std::runtime_error("frame encode failed");
            std::memcpy(packet + NP_FRAME_HEADER_WIRE_SIZE, &payload, sizeof(payload));

            for (const Endpoint& target : config.targets) {
                const int bytes = static_cast<int>(sizeof(packet));
                const int sent = sendto(sendSock, reinterpret_cast<const char*>(packet), bytes, 0, reinterpret_cast<const sockaddr*>(&target.addr), sizeof(target.addr));
                if (sent == bytes) ++sentPackets;
            }
            sentTx += txCount;
            ++batchId;
            if (config.pauseUs != 0u) std::this_thread::sleep_for(std::chrono::microseconds(config.pauseUs));
        }

        std::unordered_set<uint64_t> finalizedBatches;
        std::vector<uint64_t> latenciesMs;
        const auto listenStart = std::chrono::steady_clock::now();
        const auto deadline = listenStart + std::chrono::milliseconds(config.receiptTimeoutMs);
        uint64_t receiptPackets = 0;
        while (std::chrono::steady_clock::now() < deadline && finalizedBatches.size() < expectedBatches) {
            uint8_t packet[NP_FRAME_HEADER_WIRE_SIZE + MaxPayload];
            sockaddr_in from{};
#ifdef _WIN32
            int fromLen = sizeof(from);
#else
            socklen_t fromLen = sizeof(from);
#endif
            const int received = recvfrom(listenSock, reinterpret_cast<char*>(packet), sizeof(packet), 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (received <= 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }
            np_frame_header header{};
            if (!np_frame_decode_header(packet, static_cast<uint32_t>(received), &header) || !np_frame_validate_header(&header, static_cast<uint32_t>(received))) continue;
            if (header.kind != NP_FRAME_CERT && header.kind != NP_FRAME_FINAL_RECEIPT) continue;
            if (header.payload_size != sizeof(CertPayload)) continue;
            CertPayload cert{};
            std::memcpy(&cert, packet + NP_FRAME_HEADER_WIRE_SIZE, sizeof(cert));
            const np_hash256 digest = DigestForCert(cert, header.lane);
            if (digest.word[0] != header.digest_low || digest.word[1] != header.digest_high) continue;
            ++receiptPackets;
            if (finalizedBatches.insert(cert.batch).second) {
                const uint64_t now = NowNs();
                const uint64_t latencyMs = cert.clientSendNs == 0u ? 0u : (now - cert.clientSendNs) / 1000000u;
                latenciesMs.push_back(latencyMs);
            }
        }

        const auto elapsed = std::chrono::steady_clock::now() - start;
        const double seconds = std::chrono::duration<double>(elapsed).count();
        const double sendTps = seconds > 0.0 ? static_cast<double>(sentTx) / seconds : 0.0;
        const uint64_t finalizedTx = static_cast<uint64_t>(finalizedBatches.size()) * config.batch;
        const double finalizedTps = seconds > 0.0 ? static_cast<double>(std::min<uint64_t>(finalizedTx, sentTx)) / seconds : 0.0;
        const std::string status = finalizedBatches.size() == expectedBatches ? "PASS" : (finalizedBatches.empty() ? "NO_RECEIPTS" : "PARTIAL");
        const uint64_t p50 = Percentile(latenciesMs, 50.0);
        const uint64_t p95 = Percentile(latenciesMs, 95.0);
        const uint64_t p99 = Percentile(latenciesMs, 99.0);

        if (!config.reportJson.empty()) {
            std::ofstream out(config.reportJson);
            out << "{\n"
                << "  \"version\": \"4.0.0\",\n"
                << "  \"tx_sent\": " << sentTx << ",\n"
                << "  \"packets_sent\": " << sentPackets << ",\n"
                << "  \"receipt_packets\": " << receiptPackets << ",\n"
                << "  \"batches_final\": " << finalizedBatches.size() << ",\n"
                << "  \"batches_expected\": " << expectedBatches << ",\n"
                << "  \"elapsed_sec\": " << seconds << ",\n"
                << "  \"send_tps\": " << static_cast<uint64_t>(sendTps) << ",\n"
                << "  \"finalized_tps\": " << static_cast<uint64_t>(finalizedTps) << ",\n"
                << "  \"finality_p50_ms\": " << p50 << ",\n"
                << "  \"finality_p95_ms\": " << p95 << ",\n"
                << "  \"finality_p99_ms\": " << p99 << ",\n"
                << "  \"status\": \"" << status << "\"\n"
                << "}\n";
        }
        if (!config.reportCsv.empty()) {
            std::ofstream out(config.reportCsv);
            out << "version,tx_sent,packets_sent,receipt_packets,batches_final,batches_expected,elapsed_sec,send_tps,finalized_tps,finality_p50_ms,finality_p95_ms,finality_p99_ms,status\n";
            out << "4.0.0," << sentTx << ',' << sentPackets << ',' << receiptPackets << ',' << finalizedBatches.size() << ',' << expectedBatches << ','
                << seconds << ',' << static_cast<uint64_t>(sendTps) << ',' << static_cast<uint64_t>(finalizedTps) << ','
                << p50 << ',' << p95 << ',' << p99 << ',' << status << "\n";
        }

        std::cout << "NovaPulse flooder v4.6.0\n";
        std::cout << "targets           " << config.targets.size() << "\n";
        std::cout << "listen            " << config.listen.host << ':' << config.listen.port << "\n";
        std::cout << "tx_sent           " << sentTx << "\n";
        std::cout << "packets_sent      " << sentPackets << "\n";
        std::cout << "lanes             " << config.lanes << "\n";
        std::cout << "hot_lane          " << (config.hotLane ? "yes" : "no") << "\n";
        std::cout << "hot_cell          " << (config.hotCell ? "yes" : "no") << "\n";
        std::cout << "fixed_pulse       " << (config.fixedPulse ? "yes" : "no") << "\n";
        std::cout << "corrupt_packets   " << corruptPackets << "\n";
        std::cout << "yellow_packets    " << yellowPackets << "\n";
        std::cout << "red_packets       " << redPackets << "\n";
        std::cout << "receipt_packets   " << receiptPackets << "\n";
        std::cout << "batches_final     " << finalizedBatches.size() << '/' << expectedBatches << "\n";
        std::cout << "elapsed_sec       " << seconds << "\n";
        std::cout << "send_tps          " << static_cast<uint64_t>(sendTps) << "\n";
        std::cout << "finalized_tps     " << static_cast<uint64_t>(finalizedTps) << "\n";
        std::cout << "finality_p50_ms   " << p50 << "\n";
        std::cout << "finality_p95_ms   " << p95 << "\n";
        std::cout << "finality_p99_ms   " << p99 << "\n";
        std::cout << "report_json       " << (config.reportJson.empty() ? "none" : config.reportJson) << "\n";
        std::cout << "report_csv        " << (config.reportCsv.empty() ? "none" : config.reportCsv) << "\n";
        std::cout << "status            " << status << "\n";

        CloseSocket(sendSock);
        CloseSocket(listenSock);
        CleanupSockets();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "novaflood error: " << error.what() << "\n";
        CleanupSockets();
        return 1;
    }
}
