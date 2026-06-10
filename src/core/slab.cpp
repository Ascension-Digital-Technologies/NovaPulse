#include "novapulse/slab.hpp"
#include "novapulse/c/slab.h"
#include <cstring>
#include <stdexcept>

namespace novapulse {

Slab::Slab(std::uint32_t capacityBytes) : bytes_(capacityBytes) {}

SlabRef Slab::Write(const void* data, std::uint32_t size) {
    np_slab raw{};
    if (!np_slab_init(&raw, bytes_.data(), static_cast<std::uint32_t>(bytes_.size()))) {
        throw std::runtime_error("slab init failed");
    }
    raw.cursor = cursor_;

    np_slab_ref ref{};
    if (!np_slab_write(&raw, data, size, &ref)) {
        throw std::runtime_error("slab capacity exceeded");
    }

    cursor_ = raw.cursor;
    SlabRef out{};
    out.offset = ref.offset;
    out.size = ref.size;
    out.hashLow = ref.hash_low;
    out.hashHigh = ref.hash_high;
    return out;
}

std::string Slab::ReadString(const SlabRef& ref) const {
    np_slab raw{};
    if (!np_slab_init(&raw, const_cast<std::uint8_t*>(bytes_.data()), static_cast<std::uint32_t>(bytes_.size()))) {
        throw std::runtime_error("slab init failed");
    }
    raw.cursor = cursor_;

    const np_slab_ref cRef{ref.offset, ref.size, ref.hashLow, ref.hashHigh};
    const std::uint8_t* ptr = np_slab_ptr(&raw, cRef);
    if (ptr == nullptr) {
        throw std::runtime_error("invalid slab reference");
    }
    return std::string(reinterpret_cast<const char*>(ptr), ref.size);
}

std::uint32_t Slab::Used() const noexcept {
    return cursor_;
}

std::uint32_t Slab::Capacity() const noexcept {
    return static_cast<std::uint32_t>(bytes_.size());
}

} // namespace novapulse
