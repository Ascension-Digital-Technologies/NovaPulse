#include "novapulse/c/linux.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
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

struct Config {
    uint64_t packets = 100000;
    uint32_t payloadBytes = 256;
    uint32_t batchSize = 32;
    bool batch = false;
    uint16_t port = 9400;
};

Config Parse(int argc, char** argv) {
    Config c{};
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* n) -> std::string { if (i + 1 >= argc) throw std::invalid_argument(std::string("missing ") + n); return argv[++i]; };
        if (a == "--packets") c.packets = std::stoull(need("--packets"));
        else if (a == "--payload") c.payloadBytes = static_cast<uint32_t>(std::stoul(need("--payload")));
        else if (a == "--batch-size") c.batchSize = static_cast<uint32_t>(std::stoul(need("--batch-size")));
        else if (a == "--batch") c.batch = true;
        else if (a == "--port") c.port = static_cast<uint16_t>(std::stoul(need("--port")));
        else if (a == "--help") {
            std::cout << "novanetbench [--packets N] [--payload N] [--batch] [--batch-size N] [--port N]\n";
            std::exit(0);
        } else throw std::invalid_argument("unknown argument: " + a);
    }
    if (c.payloadBytes == 0 || c.payloadBytes > 1400) throw std::invalid_argument("payload must be 1..1400 bytes");
    if (c.batchSize == 0) c.batchSize = 1;
    if (c.batchSize > NP_LINUX_MAX_BATCH) c.batchSize = NP_LINUX_MAX_BATCH;
    return c;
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

} // namespace

int main(int argc, char** argv) {
    try {
        const Config c = Parse(argc, argv);
        StartupSockets();
        SocketHandle rx = socket(AF_INET, SOCK_DGRAM, 0);
        SocketHandle tx = socket(AF_INET, SOCK_DGRAM, 0);
        if (rx == InvalidSocket || tx == InvalidSocket) throw std::runtime_error("socket failed");
        int yes = 1;
        setsockopt(rx, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(c.port);
        if (bind(rx, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0) throw std::runtime_error("bind failed");
        SetNonBlocking(rx);

        std::atomic_bool running{true};
        std::atomic_uint_fast64_t received{0};
        std::thread receiver([&] {
            std::vector<uint8_t> buf(2048);
            while (running.load(std::memory_order_relaxed) || received.load() < c.packets) {
                sockaddr_in from{};
#ifdef _WIN32
                int fromLen = sizeof(from);
#else
                socklen_t fromLen = sizeof(from);
#endif
                const int got = recvfrom(rx, reinterpret_cast<char*>(buf.data()), static_cast<int>(buf.size()), 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
                if (got > 0) received.fetch_add(1u); else std::this_thread::sleep_for(std::chrono::microseconds(50));
                if (received.load(std::memory_order_relaxed) >= c.packets) break;
            }
        });

        std::vector<uint8_t> payload(c.payloadBytes, 0xA5);
        const auto start = std::chrono::steady_clock::now();
        uint64_t sent = 0;
        np_linux_batch_stats batchStats{};
        if (c.batch && np_linux_udp_batch_supported()) {
            std::vector<np_udp_send_packet> packets(c.batchSize);
            while (sent < c.packets) {
                const uint32_t n = static_cast<uint32_t>(std::min<uint64_t>(c.batchSize, c.packets - sent));
                for (uint32_t i = 0; i < n; ++i) {
                    packets[i].data = payload.data();
                    packets[i].size = static_cast<uint32_t>(payload.size());
                    packets[i].to_ip_be = addr.sin_addr.s_addr;
                    packets[i].to_port = c.port;
                }
                const int wrote = np_linux_send_udp_batch(static_cast<int>(tx), packets.data(), n, &batchStats);
                if (wrote > 0) sent += static_cast<uint64_t>(wrote);
            }
        } else {
            while (sent < c.packets) {
                const int wrote = sendto(tx, reinterpret_cast<const char*>(payload.data()), static_cast<int>(payload.size()), 0, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
                if (wrote == static_cast<int>(payload.size())) ++sent;
            }
        }
        const auto sendDone = std::chrono::steady_clock::now();
        const auto deadline = sendDone + std::chrono::seconds(5);
        while (received.load() < c.packets && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        running.store(false);
        receiver.join();
        const double sec = std::chrono::duration<double>(sendDone - start).count();
        const double pps = sec > 0.0 ? static_cast<double>(sent) / sec : 0.0;
        std::cout << "NovaPulse netbench v4.6.0\n";
        std::cout << "mode              " << (c.batch ? "sendmmsg" : "sendto") << "\n";
        std::cout << "packets_sent      " << sent << "\n";
        std::cout << "packets_received  " << received.load() << "\n";
        std::cout << "payload_bytes     " << c.payloadBytes << "\n";
        std::cout << "batch_size        " << c.batchSize << "\n";
        std::cout << "send_seconds      " << sec << "\n";
        std::cout << "send_packets_sec  " << static_cast<uint64_t>(pps) << "\n";
        std::cout << "batch_calls       " << batchStats.calls << "\n";
        std::cout << "status            " << (received.load() == c.packets ? "PASS" : "PARTIAL") << "\n";
        CloseSocket(rx);
        CloseSocket(tx);
        CleanupSockets();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "novanetbench error: " << e.what() << "\n";
        CleanupSockets();
        return 1;
    }
}
