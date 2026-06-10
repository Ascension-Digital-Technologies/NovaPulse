#ifndef NOVAPULSE_C_LINUX_H
#define NOVAPULSE_C_LINUX_H

#include "novapulse/c/abi.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Best-effort Linux runtime/performance helpers. Functions return 1 on success,
 * 0 when the platform does not support the request or the OS rejects it. */
int np_linux_mlock_current(void);
int np_linux_tune_udp_socket(int socket_fd, int busy_poll_us, int recv_buf_bytes, int send_buf_bytes);
int np_linux_enable_reuseport(int socket_fd);
int np_linux_detect_hugepage_kb(void);
int np_linux_detect_numa_nodes(void);
int np_linux_udp_batch_supported(void);
int np_linux_io_uring_available(void);
int np_linux_xdp_available(void);

#define NP_LINUX_MAX_BATCH 64u

typedef struct np_udp_recv_packet {
    uint8_t* data;
    uint32_t capacity;
    uint32_t size;
    uint32_t from_ip_be;
    uint16_t from_port;
} np_udp_recv_packet;

typedef struct np_udp_send_packet {
    const uint8_t* data;
    uint32_t size;
    uint32_t to_ip_be;
    uint16_t to_port;
} np_udp_send_packet;

typedef struct np_linux_batch_stats {
    uint64_t calls;
    uint64_t packets;
    uint64_t errors;
} np_linux_batch_stats;

int np_linux_recv_udp_batch(int socket_fd, np_udp_recv_packet* packets, uint32_t packet_count, np_linux_batch_stats* stats);
int np_linux_send_udp_batch(int socket_fd, const np_udp_send_packet* packets, uint32_t packet_count, np_linux_batch_stats* stats);
void* np_linux_try_alloc_huge_workspace(uint64_t bytes);
int np_linux_free_huge_workspace(void* ptr, uint64_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_LINUX_H */
