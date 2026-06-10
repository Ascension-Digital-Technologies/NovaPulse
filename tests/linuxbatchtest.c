#include "novapulse/c/linux.h"
#include <stdio.h>
#include <string.h>

#ifdef __linux__
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

int main(void) {
    (void)np_linux_detect_hugepage_kb();
    if (np_linux_detect_numa_nodes() <= 0) {
        printf("linuxbatchtest FAIL numa detection\n");
        return 1;
    }
#ifndef __linux__
    if (np_linux_udp_batch_supported() != 0) return 1;
    printf("linuxbatchtest PASS non-linux fallback\n");
    return 0;
#else
    int rx = socket(AF_INET, SOCK_DGRAM, 0);
    int tx = socket(AF_INET, SOCK_DGRAM, 0);
    if (rx < 0 || tx < 0) return 1;
    int yes = 1;
    setsockopt(rx, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(rx, (const struct sockaddr*)&addr, sizeof(addr)) != 0) return 1;
    socklen_t len = sizeof(addr);
    if (getsockname(rx, (struct sockaddr*)&addr, &len) != 0) return 1;
    int flags = fcntl(rx, F_GETFL, 0);
    fcntl(rx, F_SETFL, flags | O_NONBLOCK);

    unsigned char a[8] = {1,2,3,4,5,6,7,8};
    unsigned char b[8] = {8,7,6,5,4,3,2,1};
    np_udp_send_packet sends[2];
    memset(sends, 0, sizeof(sends));
    sends[0].data = a; sends[0].size = sizeof(a); sends[0].to_ip_be = addr.sin_addr.s_addr; sends[0].to_port = ntohs(addr.sin_port);
    sends[1].data = b; sends[1].size = sizeof(b); sends[1].to_ip_be = addr.sin_addr.s_addr; sends[1].to_port = ntohs(addr.sin_port);
    np_linux_batch_stats send_stats;
    memset(&send_stats, 0, sizeof(send_stats));
    int sent = np_linux_send_udp_batch(tx, sends, 2, &send_stats);
    if (sent != 2 || send_stats.calls == 0 || send_stats.packets != 2) {
        printf("linuxbatchtest FAIL send sent=%d calls=%llu packets=%llu\n", sent, (unsigned long long)send_stats.calls, (unsigned long long)send_stats.packets);
        return 1;
    }

    unsigned char r0[16];
    unsigned char r1[16];
    np_udp_recv_packet recvs[2];
    memset(recvs, 0, sizeof(recvs));
    recvs[0].data = r0; recvs[0].capacity = sizeof(r0);
    recvs[1].data = r1; recvs[1].capacity = sizeof(r1);
    np_linux_batch_stats recv_stats;
    memset(&recv_stats, 0, sizeof(recv_stats));
    int got = 0;
    for (int i = 0; i < 100 && got == 0; ++i) got = np_linux_recv_udp_batch(rx, recvs, 2, &recv_stats);
    close(rx);
    close(tx);
    if (got != 2 || recv_stats.calls == 0 || recv_stats.packets != 2 || recvs[0].size != 8 || recvs[1].size != 8) {
        printf("linuxbatchtest FAIL recv got=%d calls=%llu packets=%llu size0=%u size1=%u\n", got, (unsigned long long)recv_stats.calls, (unsigned long long)recv_stats.packets, recvs[0].size, recvs[1].size);
        return 1;
    }
    printf("linuxbatchtest PASS\n");
    return 0;
#endif
}
