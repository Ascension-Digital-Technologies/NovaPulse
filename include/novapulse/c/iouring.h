#ifndef NOVAPULSE_C_IOURING_H
#define NOVAPULSE_C_IOURING_H

#include "novapulse/c/abi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * io_uring UDP experiment boundary.
 *
 * v3.5 keeps normal UDP as the active dataplane. This small C boundary lets the
 * node report whether an io_uring UDP experiment was selected, available, and
 * intentionally left inactive until a real ring implementation is linked.
 */
typedef struct np_iouring_udp_plan {
    uint32_t selected;
    uint32_t available;
    uint32_t active;
    uint32_t queue_depth;
    uint32_t sqpoll;
    uint64_t digest;
} np_iouring_udp_plan;

int np_iouring_udp_plan_build(uint32_t selected, uint32_t queue_depth, uint32_t sqpoll, np_iouring_udp_plan* out);
const char* np_iouring_udp_status(const np_iouring_udp_plan* plan);

#ifdef __cplusplus
}
#endif

#endif /* NOVAPULSE_C_IOURING_H */
