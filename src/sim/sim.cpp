#include "novapulse/sim.hpp"
#include "novapulse/hash.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace novapulse {

Hash256 BuildOrderHash(EpochNumber epoch, PulseNumber pulse, LaneId lane, TxId tx, CellId cell, std::uint64_t entropy) noexcept {
    const std::uint64_t words[] = {
        epoch,
        pulse,
        static_cast<std::uint64_t>(lane),
        tx,
        cell,
        entropy
    };
    return HashWords(words);
}

bool LockTable::CanSign(CellId cell, const Hash256& orderHash) const noexcept {
    const auto found = locks_.find(cell);
    return found == locks_.end() || found->second == orderHash;
}

void LockTable::Remember(CellId cell, const Hash256& orderHash) {
    locks_[cell] = orderHash;
}

std::size_t LockTable::Size() const noexcept {
    return locks_.size();
}

bool SameLockKey(const CellLock& left, const CellLock& right) noexcept {
    return left.epoch == right.epoch &&
           left.pulse == right.pulse &&
           left.lane == right.lane &&
           left.tx == right.tx &&
           left.cell == right.cell &&
           left.orderHash == right.orderHash;
}

bool BuildCertificate(const std::vector<CellLock>& locks, std::uint16_t quorum, std::uint64_t nowMs, PulseCertificate& out) {
    if (locks.empty()) {
        return false;
    }

    std::set<ValidatorId> signers;
    const CellLock& first = locks.front();
    for (const CellLock& lock : locks) {
        if (!SameLockKey(first, lock)) {
            continue;
        }
        signers.insert(lock.signer);
    }

    if (signers.size() < quorum) {
        return false;
    }

    out.epoch = first.epoch;
    out.pulse = first.pulse;
    out.lane = first.lane;
    out.tx = first.tx;
    out.cell = first.cell;
    out.orderHash = first.orderHash;
    out.signers = std::move(signers);
    out.finalizedMs = nowMs;
    return true;
}

Simulator::Simulator(SimulatorConfig config) : config_(config), rng_(config.seed) {
    if (config_.validators == 0) {
        throw std::invalid_argument("validators must be greater than zero");
    }
    if (config_.validators < static_cast<std::uint16_t>(3 * config_.faults + 1)) {
        throw std::invalid_argument("validators must satisfy n >= 3f + 1");
    }
    validators_.reserve(config_.validators);
    for (ValidatorId id = 0; id < config_.validators; ++id) {
        ValidatorSim validator{};
        validator.id = id;
        validator.byzantine = config_.byzantineEquivocation && id < config_.faults;
        validators_.push_back(std::move(validator));
    }
}

std::uint16_t Simulator::Quorum() const noexcept {
    return static_cast<std::uint16_t>(2 * config_.faults + 1);
}

Transaction Simulator::MakeTransaction(std::uint64_t index, std::uint64_t nowMs) {
    std::uniform_real_distribution<double> rate(0.0, 1.0);
    std::uniform_int_distribution<std::uint64_t> lanePick(0, std::max<std::uint16_t>(1, config_.lanes) - 1);
    std::uniform_int_distribution<std::uint64_t> cellPick(1, 2'000'000);

    Transaction tx{};
    tx.id = index + 1;
    tx.createdMs = nowMs;
    tx.lane = static_cast<LaneId>(lanePick(rng_));

    const double klassRoll = rate(rng_);
    if (klassRoll < config_.redRate) {
        tx.klass = TransactionClass::Red;
    } else if (klassRoll < config_.redRate + config_.yellowRate) {
        tx.klass = TransactionClass::Yellow;
    } else {
        tx.klass = TransactionClass::Green;
    }

    if (rate(rng_) < config_.conflictRate) {
        tx.cell = 42 + (index % 128);
    } else {
        tx.cell = cellPick(rng_);
    }

    const std::uint64_t words[] = {tx.id, tx.createdMs, tx.lane, tx.cell, static_cast<std::uint64_t>(tx.klass)};
    tx.digest = HashWords(words);
    return tx;
}

std::uint64_t Simulator::SampleNetworkDelayMs() {
    std::normal_distribution<double> delay(65.0, 22.0);
    const double sampled = std::clamp(delay(rng_), 12.0, 180.0);
    return static_cast<std::uint64_t>(sampled);
}

std::uint64_t Simulator::Percentile(std::vector<std::uint64_t>& values, double percentile) const {
    if (values.empty()) {
        return 0;
    }
    std::sort(values.begin(), values.end());
    const double raw = percentile * static_cast<double>(values.size() - 1);
    const std::size_t index = static_cast<std::size_t>(std::round(raw));
    return values[std::min(index, values.size() - 1)];
}

std::vector<CellLock> Simulator::BuildLocks(const PulseCandidate& candidate, std::uint64_t nowMs, SimulatorMetrics& metrics) {
    std::vector<CellLock> locks;
    locks.reserve(validators_.size());

    for (ValidatorSim& validator : validators_) {
        const bool canSign = candidate.klass == TransactionClass::Green && validator.locks.CanSign(candidate.cell, candidate.orderHash);
        if (!canSign && !validator.byzantine) {
            continue;
        }

        CellLock lock{};
        lock.epoch = candidate.epoch;
        lock.pulse = candidate.pulse;
        lock.lane = candidate.lane;
        lock.tx = candidate.tx;
        lock.cell = candidate.cell;
        lock.signer = validator.id;
        lock.orderHash = candidate.orderHash;
        lock.signedMs = nowMs + SampleNetworkDelayMs();

        if (validator.byzantine && config_.byzantineEquivocation && candidate.tx % 997 == 0) {
            const std::uint64_t evilWords[] = {candidate.tx, candidate.cell, 0xBADF00DULL};
            lock.orderHash = HashWords(evilWords);
            lock.equivocated = true;
            ++metrics.equivocationDetected;
        } else if (canSign) {
            validator.locks.Remember(candidate.cell, candidate.orderHash);
        }

        locks.push_back(lock);
        ++metrics.locks;
    }

    return locks;
}

void Simulator::DetectSafetyConflict(const PulseCertificate& cert, std::map<CellId, Hash256>& finalizedCells, SimulatorMetrics& metrics) {
    const auto found = finalizedCells.find(cert.cell);
    if (found != finalizedCells.end() && found->second != cert.orderHash) {
        ++metrics.safetyConflicts;
        metrics.status = SimulatorStatus::Fail;
        return;
    }
    finalizedCells[cert.cell] = cert.orderHash;
}

SimulatorMetrics Simulator::Run() {
    SimulatorMetrics metrics{};
    std::vector<std::uint64_t> finality;
    finality.reserve(static_cast<std::size_t>(config_.txTarget));
    std::map<CellId, Hash256> finalizedCells;

    const std::uint64_t txPerPulse = std::max<std::uint64_t>(1, config_.txTarget / std::max<std::uint64_t>(1, config_.durationMs / config_.pulseMs));
    std::uint64_t txIndex = 0;

    for (std::uint64_t nowMs = 0; nowMs < config_.durationMs && txIndex < config_.txTarget; nowMs += config_.pulseMs) {
        const PulseNumber pulse = nowMs / config_.pulseMs;
        const std::uint64_t emitCount = std::min<std::uint64_t>(txPerPulse, config_.txTarget - txIndex);

        for (std::uint64_t i = 0; i < emitCount; ++i, ++txIndex) {
            Transaction tx = MakeTransaction(txIndex, nowMs);
            ++metrics.txSent;

            if (tx.klass == TransactionClass::Green) {
                ++metrics.txGreen;
            } else if (tx.klass == TransactionClass::Yellow) {
                ++metrics.txYellow;
                ++metrics.fallback;
                finality.push_back(config_.fallbackMs + SampleNetworkDelayMs());
                continue;
            } else {
                ++metrics.txRed;
                ++metrics.rejected;
                continue;
            }

            PulseCandidate candidate{};
            candidate.epoch = 1;
            candidate.pulse = pulse;
            candidate.lane = tx.lane;
            candidate.tx = tx.id;
            candidate.cell = tx.cell;
            candidate.klass = tx.klass;
            candidate.createdMs = tx.createdMs;
            candidate.orderHash = BuildOrderHash(candidate.epoch, candidate.pulse, candidate.lane, candidate.tx, candidate.cell, Mix64(tx.id ^ nowMs));

            std::vector<CellLock> locks = BuildLocks(candidate, nowMs, metrics);
            std::sort(locks.begin(), locks.end(), [](const CellLock& a, const CellLock& b) {
                return a.signedMs < b.signedMs;
            });

            std::vector<CellLock> compatible;
            compatible.reserve(locks.size());
            std::uint64_t certTime = 0;
            PulseCertificate cert{};
            for (const CellLock& lock : locks) {
                if (SameLockKey(locks.front(), lock) && !lock.equivocated) {
                    compatible.push_back(lock);
                }
                if (BuildCertificate(compatible, Quorum(), lock.signedMs, cert)) {
                    certTime = lock.signedMs;
                    break;
                }
            }

            if (certTime > 0 && certTime - tx.createdMs <= config_.fallbackMs) {
                ++metrics.certificates;
                ++metrics.fastFinalized;
                finality.push_back(certTime - tx.createdMs);
                DetectSafetyConflict(cert, finalizedCells, metrics);
            } else {
                ++metrics.fallback;
                finality.push_back(config_.fallbackMs + SampleNetworkDelayMs());
            }
        }
    }

    metrics.finalityP50Ms = static_cast<double>(Percentile(finality, 0.50));
    metrics.finalityP95Ms = static_cast<double>(Percentile(finality, 0.95));
    metrics.finalityP99Ms = static_cast<double>(Percentile(finality, 0.99));
    if (metrics.safetyConflicts != 0) {
        metrics.status = SimulatorStatus::Fail;
    }
    return metrics;
}

std::string Simulator::Report(const SimulatorConfig& config, const SimulatorMetrics& metrics) {
    std::ostringstream out;
    out << "NovaPulse / PulseDancer simulator v4.6.0\n";
    out << "validators=" << config.validators
        << " faults=" << config.faults
        << " quorum=" << (2 * config.faults + 1)
        << " lanes=" << config.lanes << "\n";
    out << "pulse_ms=" << config.pulseMs
        << " duration_ms=" << config.durationMs
        << " target_tx=" << config.txTarget << "\n\n";

    out << "pipeline\n";
    out << "  net -> parse -> verify -> classify -> pulse -> lock -> cert -> finality\n";
    out << "  hot_path_c          hash ring slab frame router affinity metrics linux ingress\n\n";

    out << "transactions\n";
    out << "  tx_sent             " << metrics.txSent << "\n";
    out << "  tx_green            " << metrics.txGreen << "\n";
    out << "  tx_yellow           " << metrics.txYellow << "\n";
    out << "  tx_red              " << metrics.txRed << "\n\n";

    out << "consensus\n";
    out << "  locks               " << metrics.locks << "\n";
    out << "  certificates        " << metrics.certificates << "\n";
    out << "  fast_finalized      " << metrics.fastFinalized << "\n";
    out << "  fallback            " << metrics.fallback << "\n";
    out << "  rejected            " << metrics.rejected << "\n";
    out << "  equivocation_seen   " << metrics.equivocationDetected << "\n";
    out << "  safety_conflicts    " << metrics.safetyConflicts << "\n\n";

    out << "latency\n";
    out << "  finality_p50_ms     " << std::fixed << std::setprecision(0) << metrics.finalityP50Ms << "\n";
    out << "  finality_p95_ms     " << std::fixed << std::setprecision(0) << metrics.finalityP95Ms << "\n";
    out << "  finality_p99_ms     " << std::fixed << std::setprecision(0) << metrics.finalityP99Ms << "\n\n";

    const char* status = metrics.status == SimulatorStatus::Pass ? "PASS" : "FAIL";
    out << "status              " << status << "\n";
    return out.str();
}

SimulatorConfig ParseSimulatorArgs(int argc, char** argv) {
    SimulatorConfig config{};
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto needValue = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                throw std::invalid_argument(std::string("missing value for ") + name);
            }
            return argv[++i];
        };

        if (arg == "--validators") {
            config.validators = static_cast<std::uint16_t>(std::stoul(needValue("--validators")));
        } else if (arg == "--faults") {
            config.faults = static_cast<std::uint16_t>(std::stoul(needValue("--faults")));
        } else if (arg == "--lanes") {
            config.lanes = static_cast<std::uint16_t>(std::stoul(needValue("--lanes")));
        } else if (arg == "--duration-ms") {
            config.durationMs = std::stoull(needValue("--duration-ms"));
        } else if (arg == "--pulse-ms") {
            config.pulseMs = std::stoull(needValue("--pulse-ms"));
        } else if (arg == "--tx") {
            config.txTarget = std::stoull(needValue("--tx"));
        } else if (arg == "--seed") {
            config.seed = std::stoull(needValue("--seed"));
        } else if (arg == "--no-equivocation") {
            config.byzantineEquivocation = false;
        } else if (arg == "--help") {
            std::cout << "novasim options: --validators N --faults F --lanes L --duration-ms MS --pulse-ms MS --tx N --seed N --no-equivocation\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("unknown argument: " + arg);
        }
    }
    return config;
}

} // namespace novapulse
