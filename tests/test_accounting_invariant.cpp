#include <cstdint>
#include <cstdlib>
#include <vector>

#include "offload/experiment.hpp"
#include "offload/offload_pipeline.hpp"
#include "offload/outcome_audit.hpp"
#include "offload/priority_queue.hpp"
#include "test_check.hpp"

int main() {
    CHECK(offload::kDefaultQueueCapacity == 64);
    CHECK(offload::PriorityQueue{}.capacity() == 64);

    const auto matrix = offload::build_phase6_matrix();
    CHECK(matrix.size() == 1020);

    std::size_t e1 = 0;
    std::size_t e2 = 0;
    std::size_t e3 = 0;
    for (const auto& cell : matrix) {
        if (cell.experiment == offload::ExperimentId::E1BandwidthSweep) {
            ++e1;
            CHECK(cell.simulated_link_mbps == 1.0 ||
                  cell.simulated_link_mbps == 2.0 ||
                  cell.simulated_link_mbps == 5.0 ||
                  cell.simulated_link_mbps == 10.0 ||
                  cell.simulated_link_mbps == 20.0 ||
                  cell.simulated_link_mbps == 50.0);
        } else if (cell.experiment == offload::ExperimentId::E2QueueCapacity) {
            ++e2;
            CHECK(cell.mode == offload::OperatingMode::Guarded);
            CHECK(cell.queue_capacity == 8 || cell.queue_capacity == 256);
        } else {
            ++e3;
        }
        CHECK(cell.mode == offload::OperatingMode::Fifo ||
              cell.mode == offload::OperatingMode::Guarded ||
              cell.mode == offload::OperatingMode::GuardedNoFallback);
    }
    CHECK(e1 == 540);
    CHECK(e2 == 120);
    CHECK(e3 == 360);

    offload::PipelineConfig config;
    config.mode = offload::OperatingMode::Guarded;
    config.seed = 101;
    config.simulated_link_mbps = 10.0;
    config.packet_loss_percent = 0.5;
    config.queue_capacity = 2;
    config.horizon_s = 10.0;
    config.estimates.valid = true;
    config.estimates.local_processing_s = 0.020;
    config.estimates.remote_processing_s = 0.005;
    config.estimates.return_delay_s = 0.010;

    std::vector<offload::Frame> frames;
    for (std::uint64_t i = 0; i < 8; ++i) {
        offload::Frame frame;
        frame.frame_id = i;
        frame.timestamp_s = static_cast<double>(i) * 0.01;
        frame.deadline_s = frame.timestamp_s + 0.40;
        frame.rarity = 0.2 + 0.1 * static_cast<double>(i);
        frame.uncertainty = 0.5;
        frame.criticality = 0.4;
        frame.similarity_penalty = 0.05;
        frame.payload.assign(4096, static_cast<std::uint8_t>(i + 1));
        frames.push_back(std::move(frame));
    }

    offload::OffloadPipeline pipeline(config);
    const offload::PipelineResult result = pipeline.run(std::move(frames));
    CHECK(result.invariant_holds);
    CHECK(result.counts.generated() == 8);
    CHECK(pipeline.audit().invariant_holds(8));

    const std::uint64_t lhs = result.counts.c1 + result.counts.c2 +
                              result.counts.n1 + result.counts.n2 +
                              result.counts.n3 + result.counts.n4 +
                              result.counts.n5 + result.counts.n6 +
                              result.counts.n7 + result.counts.n8 +
                              result.counts.r;
    CHECK(lhs == 8);

    config.mode = offload::OperatingMode::GuardedNoFallback;
    offload::OffloadPipeline ablation(config);
    std::vector<offload::Frame> tight;
    for (std::uint64_t i = 0; i < 4; ++i) {
        offload::Frame frame;
        frame.frame_id = 100 + i;
        frame.timestamp_s = static_cast<double>(i) * 0.05;
        frame.deadline_s = frame.timestamp_s + 0.001;
        frame.rarity = 0.8;
        frame.uncertainty = 0.8;
        frame.criticality = 0.8;
        frame.similarity_penalty = 0.0;
        frame.payload.assign(64 * 1024, 4);
        tight.push_back(std::move(frame));
    }
    const offload::PipelineResult ablation_result = ablation.run(std::move(tight));
    CHECK(ablation_result.invariant_holds);
    CHECK(ablation_result.counts.generated() == 4);

    return EXIT_SUCCESS;
}
