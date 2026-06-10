#pragma once

#include "novapulse/cert.hpp"
#include "novapulse/ring.hpp"
#include "novapulse/slab.hpp"
#include <cstdint>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace novapulse {

/*
 * SimulatorConfig controls one deterministic NovaPulse/PulseDancer run.
 */
struct SimulatorConfig final {
    std::uint16_t validators = 4;
    std::uint16_t faults = 1;
    std::uint16_t lanes = 6;
    std::uint64_t durationMs = 10'000;
    std::uint64_t pulseMs = 40;
    std::uint64_t fastWindowMs = 120;
    std::uint64_t fallbackMs = 500;
    std::uint64_t txTarget = 100'000;
    std::uint64_t seed = 42;
    double yellowRate = 0.010;
    double redRate = 0.003;
    double conflictRate = 0.010;
    bool byzantineEquivocation = true;
};

/*
 * SimulatorMetrics captures output suitable for release gates and benches.
 */
struct SimulatorMetrics final {
    std::uint64_t txSent = 0;
    std::uint64_t txGreen = 0;
    std::uint64_t txYellow = 0;
    std::uint64_t txRed = 0;
    std::uint64_t locks = 0;
    std::uint64_t certificates = 0;
    std::uint64_t fastFinalized = 0;
    std::uint64_t fallback = 0;
    std::uint64_t rejected = 0;
    std::uint64_t equivocationDetected = 0;
    std::uint64_t safetyConflicts = 0;
    double finalityP50Ms = 0.0;
    double finalityP95Ms = 0.0;
    double finalityP99Ms = 0.0;
    SimulatorStatus status = SimulatorStatus::Pass;
};

/*
 * ValidatorSim owns one validator's local safety state.
 */
struct ValidatorSim final {
    ValidatorId id = 0;
    bool byzantine = false;
    LockTable locks;
};

/*
 * Simulator is a deterministic event runner for the v0.1 fast path.
 */
class Simulator final {
public:
    explicit Simulator(SimulatorConfig config);

    /*
     * Run executes the simulation and returns all metrics.
     */
    SimulatorMetrics Run();

    /*
     * Report formats a clean operator-facing result block.
     */
    static std::string Report(const SimulatorConfig& config, const SimulatorMetrics& metrics);

private:
    SimulatorConfig config_;
    std::vector<ValidatorSim> validators_;
    std::mt19937_64 rng_;

    std::uint16_t Quorum() const noexcept;
    Transaction MakeTransaction(std::uint64_t index, std::uint64_t nowMs);
    std::uint64_t SampleNetworkDelayMs();
    std::uint64_t Percentile(std::vector<std::uint64_t>& values, double percentile) const;
    std::vector<CellLock> BuildLocks(const PulseCandidate& candidate, std::uint64_t nowMs, SimulatorMetrics& metrics);
    void DetectSafetyConflict(const PulseCertificate& cert, std::map<CellId, Hash256>& finalizedCells, SimulatorMetrics& metrics);
};

/*
 * ParseSimulatorArgs parses minimal command line options for apps/sim.cpp.
 */
SimulatorConfig ParseSimulatorArgs(int argc, char** argv);

} // namespace novapulse
