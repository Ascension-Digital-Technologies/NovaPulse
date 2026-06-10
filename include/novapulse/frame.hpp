#pragma once

#include "novapulse/types.hpp"
#include <cstdint>

namespace novapulse {

/*
 * FrameHeader is the compact fixed header for all network frames.
 * Payload bytes live after the header in the packet or shared slab.
 */
struct FrameHeader final {
    std::uint32_t magic = 0x4E56504C; // NVPL
    std::uint16_t version = 1;
    FrameKind kind = FrameKind::TxBatch;
    std::uint64_t network = 0;
    EpochNumber epoch = 0;
    PulseNumber pulse = 0;
    LaneId lane = 0;
    std::uint16_t flags = 0;
    std::uint32_t payloadSize = 0;
    std::uint64_t digestLow = 0;
    std::uint64_t digestHigh = 0;
};

/*
 * TileMessage is the tiny internal envelope passed between PulseDancer tiles.
 */
struct TileMessage final {
    std::uint64_t sequence = 0;
    std::uint64_t timestampNs = 0;
    TileKind kind = TileKind::Net;
    LaneId lane = 0;
    std::uint16_t sourceTile = 0;
    std::uint16_t flags = 0;
    std::uint32_t payloadOffset = 0;
    std::uint32_t payloadSize = 0;
    std::uint64_t digestLow = 0;
    std::uint64_t digestHigh = 0;
};

} // namespace novapulse
