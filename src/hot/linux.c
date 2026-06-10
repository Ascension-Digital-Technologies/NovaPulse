#define _GNU_SOURCE
#include "novapulse/c/linux.h"

#ifdef __linux__
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <dirent.h>
#include <netinet/in.h>
#endif

int np_linux_mlock_current(void) {
#ifdef __linux__
    return mlockall(MCL_CURRENT | MCL_FUTURE) == 0 ? 1 : 0;
#else
    return 0;
#endif
}

int np_linux_enable_reuseport(int socket_fd) {
#ifdef __linux__
#ifdef SO_REUSEPORT
    int yes = 1;
    return setsockopt(socket_fd, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof(yes)) == 0 ? 1 : 0;
#else
    (void)socket_fd;
    return 0;
#endif
#else
    (void)socket_fd;
    return 0;
#endif
}

int np_linux_tune_udp_socket(int socket_fd, int busy_poll_us, int recv_buf_bytes, int send_buf_bytes) {
#ifdef __linux__
    int ok = 1;
    if (recv_buf_bytes > 0) ok &= (setsockopt(socket_fd, SOL_SOCKET, SO_RCVBUF, &recv_buf_bytes, sizeof(recv_buf_bytes)) == 0);
    if (send_buf_bytes > 0) ok &= (setsockopt(socket_fd, SOL_SOCKET, SO_SNDBUF, &send_buf_bytes, sizeof(send_buf_bytes)) == 0);
#ifdef SO_BUSY_POLL
    if (busy_poll_us > 0) ok &= (setsockopt(socket_fd, SOL_SOCKET, SO_BUSY_POLL, &busy_poll_us, sizeof(busy_poll_us)) == 0);
#else
    (void)busy_poll_us;
#endif
    return ok ? 1 : 0;
#else
    (void)socket_fd; (void)busy_poll_us; (void)recv_buf_bytes; (void)send_buf_bytes;
    return 0;
#endif
}

int np_linux_detect_hugepage_kb(void) {
#ifdef __linux__
    FILE* file = fopen("/proc/meminfo", "r");
    if (file == 0) return 0;
    char line[256];
    int kb = 0;
    while (fgets(line, sizeof(line), file) != 0) {
        if (sscanf(line, "Hugepagesize: %d kB", &kb) == 1) break;
    }
    fclose(file);
    return kb;
#else
    return 0;
#endif
}

int np_linux_detect_numa_nodes(void) {
#ifdef __linux__
    DIR* dir = opendir("/sys/devices/system/node");
    if (dir == 0) return 1;
    int count = 0;
    struct dirent* entry = 0;
    while ((entry = readdir(dir)) != 0) {
        if (strncmp(entry->d_name, "node", 4) == 0) {
            const char* p = entry->d_name + 4;
            if (*p >= '0' && *p <= '9') ++count;
        }
    }
    closedir(dir);
    return count > 0 ? count : 1;
#else
    return 1;
#endif
}

int np_linux_udp_batch_supported(void) {
#ifdef __linux__
    return 1;
#else
    return 0;
#endif
}

int np_linux_io_uring_available(void) {
#ifdef __linux__
    return access("/proc/sys/kernel/io_uring_disabled", F_OK) == 0 ? 1 : 0;
#else
    return 0;
#endif
}

int np_linux_xdp_available(void) {
#ifdef __linux__
    return access("/sys/fs/bpf", F_OK) == 0 ? 1 : 0;
#else
    return 0;
#endif
}

int np_linux_recv_udp_batch(int socket_fd, np_udp_recv_packet* packets, uint32_t packet_count, np_linux_batch_stats* stats) {
#ifdef __linux__
    if (packets == 0 || packet_count == 0) return 0;
    if (packet_count > NP_LINUX_MAX_BATCH) packet_count = NP_LINUX_MAX_BATCH;
    struct mmsghdr messages[NP_LINUX_MAX_BATCH];
    struct iovec iovecs[NP_LINUX_MAX_BATCH];
    struct sockaddr_in addrs[NP_LINUX_MAX_BATCH];
    memset(messages, 0, sizeof(messages));
    memset(addrs, 0, sizeof(addrs));
    for (uint32_t i = 0; i < packet_count; ++i) {
        iovecs[i].iov_base = packets[i].data;
        iovecs[i].iov_len = packets[i].capacity;
        messages[i].msg_hdr.msg_iov = &iovecs[i];
        messages[i].msg_hdr.msg_iovlen = 1;
        messages[i].msg_hdr.msg_name = &addrs[i];
        messages[i].msg_hdr.msg_namelen = sizeof(addrs[i]);
    }
    int received = recvmmsg(socket_fd, messages, packet_count, MSG_DONTWAIT, 0);
    if (stats != 0) ++stats->calls;
    if (received <= 0) {
        if (stats != 0 && received < 0 && errno != EAGAIN && errno != EWOULDBLOCK) ++stats->errors;
        return 0;
    }
    for (int i = 0; i < received; ++i) {
        packets[i].size = messages[i].msg_len;
        packets[i].from_ip_be = addrs[i].sin_addr.s_addr;
        packets[i].from_port = ntohs(addrs[i].sin_port);
    }
    if (stats != 0) stats->packets += (uint64_t)received;
    return received;
#else
    (void)socket_fd; (void)packets; (void)packet_count; (void)stats;
    return 0;
#endif
}

int np_linux_send_udp_batch(int socket_fd, const np_udp_send_packet* packets, uint32_t packet_count, np_linux_batch_stats* stats) {
#ifdef __linux__
    if (packets == 0 || packet_count == 0) return 0;
    if (packet_count > NP_LINUX_MAX_BATCH) packet_count = NP_LINUX_MAX_BATCH;
    struct mmsghdr messages[NP_LINUX_MAX_BATCH];
    struct iovec iovecs[NP_LINUX_MAX_BATCH];
    struct sockaddr_in addrs[NP_LINUX_MAX_BATCH];
    memset(messages, 0, sizeof(messages));
    memset(addrs, 0, sizeof(addrs));
    for (uint32_t i = 0; i < packet_count; ++i) {
        addrs[i].sin_family = AF_INET;
        addrs[i].sin_addr.s_addr = packets[i].to_ip_be;
        addrs[i].sin_port = htons(packets[i].to_port);
        iovecs[i].iov_base = (void*)packets[i].data;
        iovecs[i].iov_len = packets[i].size;
        messages[i].msg_hdr.msg_iov = &iovecs[i];
        messages[i].msg_hdr.msg_iovlen = 1;
        messages[i].msg_hdr.msg_name = &addrs[i];
        messages[i].msg_hdr.msg_namelen = sizeof(addrs[i]);
    }
    int sent = sendmmsg(socket_fd, messages, packet_count, MSG_DONTWAIT);
    if (stats != 0) ++stats->calls;
    if (sent <= 0) {
        if (stats != 0 && sent < 0 && errno != EAGAIN && errno != EWOULDBLOCK) ++stats->errors;
        return 0;
    }
    if (stats != 0) stats->packets += (uint64_t)sent;
    return sent;
#else
    (void)socket_fd; (void)packets; (void)packet_count; (void)stats;
    return 0;
#endif
}

void* np_linux_try_alloc_huge_workspace(uint64_t bytes) {
#ifdef __linux__
    if (bytes == 0) return 0;
    void* ptr = 0;
#ifdef MAP_HUGETLB
    ptr = mmap(0, (size_t)bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB, -1, 0);
    if (ptr != MAP_FAILED) return ptr;
#endif
    ptr = mmap(0, (size_t)bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) return 0;
#ifdef MADV_HUGEPAGE
    (void)madvise(ptr, (size_t)bytes, MADV_HUGEPAGE);
#endif
    return ptr;
#else
    (void)bytes;
    return 0;
#endif
}

int np_linux_free_huge_workspace(void* ptr, uint64_t bytes) {
#ifdef __linux__
    if (ptr == 0 || bytes == 0) return 0;
    return munmap(ptr, (size_t)bytes) == 0 ? 1 : 0;
#else
    (void)ptr; (void)bytes;
    return 0;
#endif
}
