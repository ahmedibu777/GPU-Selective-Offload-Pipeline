#include <cstdint>
#include <cstdlib>
#include <vector>

#include "offload/common/types.hpp"
#include "offload/offload_pipeline.hpp"
#include "test_check.hpp"

namespace {

offload::Frame make_frame(std::uint64_t id, double timestamp_s, double slack_s,
                          std::size_t payload_bytes) {
    offload::Frame frame;
    frame.frame_id = id;
    frame.timestamp_s = timestamp_s;
    frame.deadline_s = timestamp_s + slack_s;
    frame.rarity = 0.9;
    frame.uncertainty = 0.8;
    frame.criticality = 0.7;
    frame.similarity_penalty = 0.1;
    frame.payload.assign(payload_bytes, 1);
    return frame;
}

}  // namespace

int main() {
    offload::PipelineConfig config;
    config.mode = offload::OperatingMode::Fifo;
    config.seed = 101;
    config.simulated_link_mbps = 50.0;
    config.packet_loss_percent = 0.0;
    config.queue_capacity = 64;
    config.horizon_s = offload::kSimulationHorizonS;
    config.estimates.link_mbps = 50.0;
    config.estimates.remote_processing_s = 0.005;
    config.estimates.return_delay_s = 0.010;
    config.estimates.valid = true;

    std::vector<offload::Frame> frames;
    frames.push_back(make_frame(1, 9.50, 1.0, 1024));     // before horizon
    frames.push_back(make_frame(2, 9.90, 0.20, 1024));    // at/near horizon
    frames.push_back(make_frame(3, 10.00, 1.0, 1024));    // not generated
    frames.push_back(make_frame(4, 10.05, 1.0, 1024));    // not generated
    frames.push_back(make_frame(5, 9.95, 2.0, 200 * 1024));  // in-flight chunks

    offload::OffloadPipeline pipeline(config);
    const offload::PipelineResult result = pipeline.run(frames);

    CHECK(result.metrics.frames_seen == 3);
    CHECK(result.invariant_holds);
    CHECK(pipeline.audit().has_outcome(1));
    CHECK(pipeline.audit().has_outcome(2));
    CHECK(pipeline.audit().has_outcome(5));
    CHECK(!pipeline.audit().has_outcome(3));
    CHECK(!pipeline.audit().has_outcome(4));

    const auto o1 = pipeline.audit().outcome_of(1);
    CHECK(o1.has_value());
    CHECK(*o1 == offload::OutcomeCode::C1OnTimeRemote ||
          *o1 == offload::OutcomeCode::N2RemoteLate ||
          *o1 == offload::OutcomeCode::N7PendingAtHorizon);

    CHECK(pipeline.audit().outcome_of(5).has_value());
    const auto o5 = *pipeline.audit().outcome_of(5);
    CHECK(o5 == offload::OutcomeCode::N7PendingAtHorizon ||
          o5 == offload::OutcomeCode::C1OnTimeRemote ||
          o5 == offload::OutcomeCode::N2RemoteLate);

    // Frames 3 and 4 are outside the horizon and were never generated, so they
    // must have no recorded outcome: outcome_of returns std::nullopt, never the
    // N7 sentinel, for a missing frame.
    CHECK(!pipeline.audit().outcome_of(3).has_value());
    CHECK(!pipeline.audit().outcome_of(4).has_value());

    return EXIT_SUCCESS;
}
