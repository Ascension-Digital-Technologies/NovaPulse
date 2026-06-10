#pragma once

#include "novapulse/types.hpp"
#include <cstdint>
#include <string>

namespace novapulse {

/*
 * TileStats is the common operator-facing telemetry block for a tile.
 */
struct TileStats final {
    std::uint64_t received = 0;
    std::uint64_t emitted = 0;
    std::uint64_t dropped = 0;
    std::uint64_t busyTicks = 0;
};

/*
 * TileConfig describes one deterministic tile instance.
 */
struct TileConfig final {
    TileKind kind = TileKind::Net;
    std::uint16_t id = 0;
    std::uint16_t core = 0;
    std::string name;
};

/*
 * Tile is the lightweight base object used by the v0.1 simulator.
 */
class Tile {
public:
    explicit Tile(TileConfig config) : config_(std::move(config)) {}
    virtual ~Tile() = default;

    Tile(const Tile&) = delete;
    Tile& operator=(const Tile&) = delete;

    /*
     * Tick advances the tile by one simulator step.
     */
    virtual void Tick(std::uint64_t nowMs) noexcept = 0;

    /*
     * Config returns immutable tile configuration.
     */
    const TileConfig& Config() const noexcept { return config_; }

    /*
     * Stats returns immutable tile telemetry.
     */
    const TileStats& Stats() const noexcept { return stats_; }

protected:
    TileConfig config_;
    TileStats stats_;
};

} // namespace novapulse
