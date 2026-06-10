#include "novapulse/sim.hpp"
#include <exception>
#include <iostream>

/*
 * sim.cpp launches the deterministic NovaPulse/PulseDancer v0.1 simulator.
 */
int main(int argc, char** argv) {
    try {
        novapulse::SimulatorConfig config = novapulse::ParseSimulatorArgs(argc, argv);
        novapulse::Simulator simulator(config);
        const novapulse::SimulatorMetrics metrics = simulator.Run();
        std::cout << novapulse::Simulator::Report(config, metrics);
        return metrics.status == novapulse::SimulatorStatus::Pass ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "novasim error: " << error.what() << "\n";
        return 1;
    }
}
