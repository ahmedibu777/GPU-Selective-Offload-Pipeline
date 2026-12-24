#include "offload/experiment.hpp"

#include <iostream>

namespace offload {
namespace {

void append_cells(std::vector<ExperimentCell>& cells,
                  ExperimentId experiment,
                  OperatingMode mode,
                  double bandwidth,
                  std::size_t capacity,
                  double deadline_multiplier,
                  std::uint64_t seed_begin,
                  std::uint64_t seed_end) {
    for (std::uint64_t seed = seed_begin; seed <= seed_end; ++seed) {
        ExperimentCell cell;
        cell.experiment = experiment;
        cell.mode = mode;
        cell.seed = seed;
        cell.simulated_link_mbps = bandwidth;
        cell.queue_capacity = capacity;
        cell.deadline_multiplier = deadline_multiplier;
        cells.push_back(cell);
    }
}

}  // namespace

std::vector<ExperimentCell> build_phase6_matrix() {
    std::vector<ExperimentCell> cells;
    const OperatingMode modes[] = {OperatingMode::Fifo, OperatingMode::Guarded,
                                   OperatingMode::GuardedNoFallback};

    const double e1_bandwidths[] = {1.0, 2.0, 5.0, 10.0, 20.0, 50.0};
    for (double bandwidth : e1_bandwidths) {
        for (OperatingMode mode : modes) {
            append_cells(cells, ExperimentId::E1BandwidthSweep, mode, bandwidth,
                         kDefaultQueueCapacity, 1.0, 101, 130);
        }
    }

    const std::size_t e2_capacities[] = {8, 256};
    const double e2_bandwidths[] = {2.0, 10.0};
    for (std::size_t capacity : e2_capacities) {
        for (double bandwidth : e2_bandwidths) {
            append_cells(cells, ExperimentId::E2QueueCapacity,
                         OperatingMode::Guarded, bandwidth, capacity, 1.0, 101,
                         130);
        }
    }

    const double e3_multipliers[] = {0.5, 2.0};
    const double e3_bandwidths[] = {2.0, 10.0};
    for (double multiplier : e3_multipliers) {
        for (double bandwidth : e3_bandwidths) {
            for (OperatingMode mode : modes) {
                append_cells(cells, ExperimentId::E3DeadlineMultiplier, mode,
                             bandwidth, kDefaultQueueCapacity, multiplier, 101,
                             130);
            }
        }
    }

    return cells;
}

int run_experiment(const ExperimentOptions& options) {
    const std::vector<ExperimentCell> matrix = build_phase6_matrix();
    std::cout << "phase6_matrix_cells=" << matrix.size() << "\n";
    if (options.dry_run) {
        std::cout << "dry_run=true; 1,020-run sweep not executed\n";
        return matrix.size() == 1020 ? 0 : 1;
    }

    std::cerr << "Live Phase 6 sweep is gated. Re-run with dry_run after "
                 "review, or execute only after protocol-phase6.md is committed.\n";
    return 2;
}

}  // namespace offload
