#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "offload/offload_pipeline.hpp"

namespace offload {

enum class ExperimentId : std::uint8_t {
    E1BandwidthSweep = 1,
    E2QueueCapacity = 2,
    E3DeadlineMultiplier = 3
};

struct ExperimentCell {
    ExperimentId experiment{ExperimentId::E1BandwidthSweep};
    OperatingMode mode{OperatingMode::Guarded};
    std::uint64_t seed{101};
    double simulated_link_mbps{8.0};
    std::size_t queue_capacity{kDefaultQueueCapacity};
    double deadline_multiplier{1.0};
};

struct ExperimentOptions {
    std::string output_dir{"../eval-output"};
    bool dry_run{true};
    std::uint64_t seed_begin{101};
    std::uint64_t seed_end{130};
};

// Builds the Phase 6 matrix (E1+E2+E3 = 1,020 cells).
std::vector<ExperimentCell> build_phase6_matrix();

// Synthetic seeded trace used by every mode for a given seed.
// Matches tests/test_cross_mode_identity.cpp.
std::vector<Frame> generate_phase6_stream(std::uint64_t seed,
                                          double horizon_s = kSimulationHorizonS);

int run_experiment(const ExperimentOptions& options);

}  // namespace offload
