#pragma once

#include <cstdint>
#include <vector>

#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"
#include "offload/event_selector.hpp"
#include "offload/local_processor.hpp"
#include "offload/offload_worker.hpp"
#include "offload/outcome_audit.hpp"
#include "offload/priority_queue.hpp"
#include "offload/safety_guard.hpp"

namespace offload {

struct PipelineConfig {
    OperatingMode mode{OperatingMode::Guarded};
    std::uint64_t seed{101};
    double simulated_link_mbps{8.0};
    double packet_loss_percent{0.5};
    std::size_t queue_capacity{kDefaultQueueCapacity};
    double ingest_delay_s{0.0};
    double horizon_s{kSimulationHorizonS};
    double deadline_multiplier{1.0};
    TimingEstimates estimates{};
    ValueWeights weights{0.30, 0.25, 0.35, 0.10};
};

struct PipelineResult {
    OutcomeCounts counts{};
    OffloadMetrics metrics{};
    double dcr{};
    double dcr_all{};
    bool invariant_holds{false};
};

class OffloadPipeline {
public:
    explicit OffloadPipeline(PipelineConfig config);

    PipelineResult run(std::vector<Frame> frames);

    const PipelineConfig& config() const;
    const OutcomeAudit& audit() const;

private:
    PipelineConfig config_;
    EventSelector selector_;
    PriorityQueue queue_;
    SafetyGuard guard_;
    OffloadWorker worker_;
    LocalProcessor local_;
    OutcomeAudit audit_;
};

}  // namespace offload
