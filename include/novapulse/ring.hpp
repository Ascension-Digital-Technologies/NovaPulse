#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <type_traits>

namespace novapulse {

/*
 * Ring is a fixed-capacity single-producer single-consumer queue.
 * The capacity must be a power of two so indexing can use a cheap bit mask.
 */
template <typename T, std::uint64_t Capacity>
class Ring final {
    static_assert(Capacity >= 2, "Ring capacity must be at least two");
    static_assert((Capacity & (Capacity - 1)) == 0, "Ring capacity must be a power of two");
    static_assert(std::is_default_constructible_v<T>, "Ring item must be default constructible");

public:
    /*
     * Push writes an item if the ring has space.
     */
    bool Push(const T& item) noexcept {
        const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
        const std::uint64_t next = tail + 1;
        const std::uint64_t head = head_.load(std::memory_order_acquire);
        if (next - head > Capacity) {
            drops_.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        slots_[tail & Mask] = item;
        tail_.store(next, std::memory_order_release);
        return true;
    }

    /*
     * Pop reads an item if the ring has data.
     */
    bool Pop(T& out) noexcept {
        const std::uint64_t head = head_.load(std::memory_order_relaxed);
        const std::uint64_t tail = tail_.load(std::memory_order_acquire);
        if (head == tail) {
            return false;
        }
        out = slots_[head & Mask];
        head_.store(head + 1, std::memory_order_release);
        return true;
    }

    /*
     * Size returns an approximate current occupancy.
     */
    std::uint64_t Size() const noexcept {
        const std::uint64_t head = head_.load(std::memory_order_acquire);
        const std::uint64_t tail = tail_.load(std::memory_order_acquire);
        return tail - head;
    }

    /*
     * Drops returns how many pushes failed because the ring was full.
     */
    std::uint64_t Drops() const noexcept {
        return drops_.load(std::memory_order_relaxed);
    }

private:
    static constexpr std::uint64_t Mask = Capacity - 1;

    alignas(64) std::atomic<std::uint64_t> head_{0};
    alignas(64) std::atomic<std::uint64_t> tail_{0};
    alignas(64) std::atomic<std::uint64_t> drops_{0};
    alignas(64) std::array<T, Capacity> slots_{};
};

} // namespace novapulse
