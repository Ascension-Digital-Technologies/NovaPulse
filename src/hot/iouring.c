#include "novapulse/c/iouring.h"
#include "novapulse/c/linux.h"
#include "novapulse/c/hash.h"

int np_iouring_udp_plan_build(uint32_t selected, uint32_t queue_depth, uint32_t sqpoll, np_iouring_udp_plan* out) {
    if (!out) return 0;
    if (queue_depth == 0u) queue_depth = 64u;
    out->selected = selected ? 1u : 0u;
    out->available = np_linux_io_uring_available() ? 1u : 0u;
    out->active = 0u; /* The production dataplane remains UDP until an audited ring backend is linked. */
    out->queue_depth = queue_depth;
    out->sqpoll = sqpoll ? 1u : 0u;
    const uint64_t words[5] = {out->selected, out->available, out->active, out->queue_depth, out->sqpoll};
    np_hash256 h = np_hash_words(words, 5u);
    out->digest = h.word[0] ^ h.word[1] ^ h.word[2] ^ h.word[3];
    return 1;
}

const char* np_iouring_udp_status(const np_iouring_udp_plan* plan) {
    if (!plan || !plan->selected) return "not-selected";
    if (!plan->available) return "unavailable";
    if (!plan->active) return "boundary-only";
    return "active";
}
