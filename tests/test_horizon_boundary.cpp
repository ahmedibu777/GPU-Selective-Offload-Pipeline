#include <cstdlib>
#include <cstdint>
#include <vector>

#include "offload/local_processor.hpp"
#include "offload/outcome.hpp"
#include "test_check.hpp"

namespace {

struct ChunkEvent {
    std::size_t chunk_index{};
    double finish_time_s{};
    bool acked{false};
};

// Simulates folding chunk events against the 10.0 s horizon for a multi-chunk frame.
offload::Outcome evaluate_multichunk_at_horizon(const std::vector<ChunkEvent>& chunks,
                                                double deadline_s,
                                                double horizon_s,
                                                std::size_t& out_in_flight_chunks) {
    out_in_flight_chunks = 0;
    bool all_done_by_horizon = true;
    double last_finish_s = 0.0;

    for (const ChunkEvent& ch : chunks) {
        if (!ch.acked || ch.finish_time_s > horizon_s) {
            all_done_by_horizon = false;
            ++out_in_flight_chunks;
        }
        if (ch.finish_time_s > last_finish_s) {
            last_finish_s = ch.finish_time_s;
        }
    }

    offload::FrameOutcomeFacts f;
    f.path = offload::ExecutionPath::Remote;
    f.deadline_s = deadline_s;
    f.horizon_s = horizon_s;
    f.completed = all_done_by_horizon;
    f.completion_time_s = last_finish_s;
    return offload::classify_outcome(f);
}

}  // namespace

int main() {
    constexpr double kH = offload::kPhase6HorizonS;  // 10.0 s
    offload::OutcomeLedger ledger;

    // 1. Arrivals at t == 10.0 and t > 10.0 are outside [0, 10.0) generation window.
    CHECK(!ledger.register_generated(900, 10.0, kH));
    CHECK(!ledger.register_generated(901, 10.05, kH));
    CHECK(!ledger.register_generated(902, -0.001, kH));
    CHECK(ledger.generated() == 0);

    // 2. Completion BEFORE horizon (9.999 s <= 10.0 s, <= deadline) -> C1.
    {
        CHECK(ledger.register_generated(1, 9.5, kH));
        offload::FrameOutcomeFacts f;
        f.path = offload::ExecutionPath::Remote;
        f.deadline_s = 10.0;
        f.horizon_s = kH;
        f.completed = true;
        f.completion_time_s = 9.999;
        CHECK(ledger.record_outcome(1, offload::classify_outcome(f)));
        CHECK(ledger.count(offload::Outcome::C1_CompletedRemoteOnTime) == 1);
    }

    // 3. Completion AT EXACT horizon (10.0 s == 10.0 s, <= deadline) -> C1.
    {
        CHECK(ledger.register_generated(2, 9.5, kH));
        offload::FrameOutcomeFacts f;
        f.path = offload::ExecutionPath::Remote;
        f.deadline_s = 10.0;
        f.horizon_s = kH;
        f.completed = true;
        f.completion_time_s = 10.0;
        CHECK(ledger.record_outcome(2, offload::classify_outcome(f)));
        CHECK(ledger.count(offload::Outcome::C1_CompletedRemoteOnTime) == 2);
    }

    // 4. Completion AFTER horizon (10.001 s > 10.0 s) with deadline > horizon -> R.
    {
        CHECK(ledger.register_generated(3, 9.8, kH));
        offload::FrameOutcomeFacts f;
        f.path = offload::ExecutionPath::Remote;
        f.deadline_s = 10.5;
        f.horizon_s = kH;
        f.completed = true;
        f.completion_time_s = 10.001;
        CHECK(ledger.record_outcome(3, offload::classify_outcome(f)));
        CHECK(ledger.count(offload::Outcome::R_ResidualInHorizon) == 1);
    }

    // 5. Multi-chunk frame: chunks 0..1 ACKed <= 10.0 s, chunk 2 in-flight ending 10.05 s,
    //    deadline 11.0 s -> R (never partially counted as C1).
    {
        CHECK(ledger.register_generated(4, 9.8, kH));
        const std::vector<ChunkEvent> chunks = {
            {0, 9.90, true},
            {1, 9.98, true},
            {2, 10.05, true}
        };
        std::size_t in_flight = 0;
        const auto o = evaluate_multichunk_at_horizon(chunks, 11.0, kH, in_flight);
        CHECK(in_flight == 1);
        CHECK(o == offload::Outcome::R_ResidualInHorizon);
        CHECK(ledger.record_outcome(4, o));
    }

    // 6. Multi-chunk frame: chunk 2 in-flight past horizon, deadline 9.95 s <= 10.0 s -> N4.
    {
        CHECK(ledger.register_generated(5, 9.7, kH));
        const std::vector<ChunkEvent> chunks = {
            {0, 9.85, true},
            {1, 9.99, true},
            {2, 10.05, true}
        };
        std::size_t in_flight = 0;
        const auto o = evaluate_multichunk_at_horizon(chunks, 9.95, kH, in_flight);
        CHECK(in_flight == 1);
        CHECK(o == offload::Outcome::N4_DeadlineMissRemote);
        CHECK(ledger.record_outcome(5, o));
    }

    // 7. LocalProcessor exact boundary at 10.0 s (C2) vs after 10.0 s (R).
    {
        offload::LocalProcessorConfig cfg;
        cfg.base_service_time_s = 0.02;
        cfg.per_byte_time_s = 0.0;
        cfg.queue_capacity = 0;
        offload::LocalProcessor local(cfg);

        CHECK(ledger.register_generated(6, 9.98, kH));
        const auto r1 = local.submit({6, 9.98, 10.0, 1024});
        CHECK(r1.admitted);
        offload::FrameOutcomeFacts f1;
        f1.path = offload::ExecutionPath::Local;
        f1.deadline_s = 10.0;
        f1.horizon_s = kH;
        f1.completed = true;
        f1.completion_time_s = r1.completion_time_s;  // 10.0 s
        CHECK(offload::classify_outcome(f1) == offload::Outcome::C2_CompletedLocalOnTime);
        CHECK(ledger.record_outcome(6, offload::classify_outcome(f1)));

        CHECK(ledger.register_generated(7, 9.99, kH));
        const auto r2 = local.submit({7, 9.99, 10.5, 1024});  // finishes at 10.02 s
        CHECK(r2.admitted);
        offload::FrameOutcomeFacts f2;
        f2.path = offload::ExecutionPath::Local;
        f2.deadline_s = 10.5;
        f2.horizon_s = kH;
        f2.completed = true;
        f2.completion_time_s = r2.completion_time_s;
        CHECK(offload::classify_outcome(f2) == offload::Outcome::R_ResidualInHorizon);
        CHECK(ledger.record_outcome(7, offload::classify_outcome(f2)));
    }

    CHECK(ledger.generated() == 7);
    CHECK(ledger.invariant_holds());
    CHECK(ledger.count(offload::Outcome::C1_CompletedRemoteOnTime) == 2);
    CHECK(ledger.count(offload::Outcome::C2_CompletedLocalOnTime) == 1);
    CHECK(ledger.count(offload::Outcome::N4_DeadlineMissRemote) == 1);
    CHECK(ledger.count(offload::Outcome::R_ResidualInHorizon) == 3);

    return EXIT_SUCCESS;
}
