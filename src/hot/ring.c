#include "novapulse/c/ring.h"
#include <string.h>

static int np_power_of_two(uint64_t value) {
    return value >= 2u && ((value & (value - 1u)) == 0u);
}

int np_ring_init(np_ring* ring, void* slot_memory, uint64_t capacity, uint32_t item_size) {
    if (ring == 0 || slot_memory == 0 || item_size == 0 || !np_power_of_two(capacity)) {
        return 0;
    }
    atomic_init(&ring->head, 0u);
    atomic_init(&ring->tail, 0u);
    atomic_init(&ring->drops, 0u);
    ring->capacity = capacity;
    ring->mask = capacity - 1u;
    ring->item_size = item_size;
    ring->slots = (uint8_t*)slot_memory;
    return 1;
}

int np_ring_push(np_ring* ring, const void* item) {
    if (ring == 0 || item == 0) {
        return 0;
    }
    const uint64_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    const uint64_t next = tail + 1u;
    const uint64_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    if (next - head > ring->capacity) {
        atomic_fetch_add_explicit(&ring->drops, 1u, memory_order_relaxed);
        return 0;
    }
    memcpy(ring->slots + ((tail & ring->mask) * (uint64_t)ring->item_size), item, ring->item_size);
    atomic_store_explicit(&ring->tail, next, memory_order_release);
    return 1;
}

int np_ring_pop(np_ring* ring, void* out_item) {
    if (ring == 0 || out_item == 0) {
        return 0;
    }
    const uint64_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    const uint64_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    if (head == tail) {
        return 0;
    }
    memcpy(out_item, ring->slots + ((head & ring->mask) * (uint64_t)ring->item_size), ring->item_size);
    atomic_store_explicit(&ring->head, head + 1u, memory_order_release);
    return 1;
}

uint64_t np_ring_size(const np_ring* ring) {
    if (ring == 0) {
        return 0u;
    }
    const uint64_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    const uint64_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    return tail - head;
}

uint64_t np_ring_drops(const np_ring* ring) {
    if (ring == 0) {
        return 0u;
    }
    return atomic_load_explicit(&ring->drops, memory_order_relaxed);
}

void np_ring_reset(np_ring* ring) {
    if (ring == 0) {
        return;
    }
    atomic_store_explicit(&ring->head, 0u, memory_order_relaxed);
    atomic_store_explicit(&ring->tail, 0u, memory_order_relaxed);
    atomic_store_explicit(&ring->drops, 0u, memory_order_relaxed);
}
