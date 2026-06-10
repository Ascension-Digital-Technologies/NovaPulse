#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace novapulse {

/*
 * SlabRef points to immutable bytes in the shared slab.
 */
struct SlabRef final {
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    std::uint64_t hashLow = 0;
    std::uint64_t hashHigh = 0;
};

/*
 * Slab is a simple fixed-capacity byte arena for v0.1 simulation.
 * Production PulseDancer should use huge pages and per-NUMA workspaces.
 */
class Slab final {
public:
    explicit Slab(std::uint32_t capacityBytes);

    /*
     * Write copies bytes into the slab and returns their reference.
     */
    SlabRef Write(const void* data, std::uint32_t size);

    /*
     * ReadString returns a string copy from a slab reference.
     */
    std::string ReadString(const SlabRef& ref) const;

    /*
     * Used returns bytes consumed in the slab.
     */
    std::uint32_t Used() const noexcept;

    /*
     * Capacity returns total bytes in the slab.
     */
    std::uint32_t Capacity() const noexcept;

private:
    std::vector<std::uint8_t> bytes_;
    std::uint32_t cursor_ = 0;
};

} // namespace novapulse
