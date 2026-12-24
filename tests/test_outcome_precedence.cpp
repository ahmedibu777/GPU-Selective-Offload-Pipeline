#include <cstdlib>

#include "offload/outcome.hpp"
#include "test_check.hpp"

int main() {
    using offload::ExecutionPath;
    using offload::FrameOutcomeFacts;
    using offload::Outcome;
    using offload::classify_outcome;

    // P1: Selector filter (N8) dominates every downstream flag.
    {
        FrameOutcomeFacts f;
        f.selector_filtered_out = true;
        f.guard_rejected_no_fallback = true;
        f.queue_admission_dropped = true;
        f.path = ExecutionPath::Remote;
        f.completed = true;
        f.completion_time_s = 1.0;
        f.deadline_s = 2.0;
        CHECK(classify_outcome(f) == Outcome::N8_SelectorFilteredOut);
    }

    // P2: Guard reject without fallback (N1) dominates execution fields.
    {
        FrameOutcomeFacts f;
        f.guard_rejected_no_fallback = true;
        f.path = ExecutionPath::Local;
        f.completed = true;
        f.completion_time_s = 1.0;
        f.deadline_s = 2.0;
        CHECK(classify_outcome(f) == Outcome::N1_GuardRejectedNoFallback);
    }

    // Guard reject WITH fallback is NOT N1; outcome follows local path.
    {
        FrameOutcomeFacts f;
        f.guard_rejected_no_fallback = false;
        f.path = ExecutionPath::Local;
        f.completed = true;
        f.completion_time_s = 1.5;
        f.deadline_s = 2.0;
        CHECK(classify_outcome(f) == Outcome::C2_CompletedLocalOnTime);

        f.completion_time_s = 2.001;
        CHECK(classify_outcome(f) == Outcome::N5_DeadlineMissLocal);
    }

    // P3: Queue admission drop (N2) and eviction (N6).
    {
        FrameOutcomeFacts f;
        f.queue_admission_dropped = true;
        f.queue_evicted = true;
        CHECK(classify_outcome(f) == Outcome::N2_QueueAdmissionDrop);

        f.queue_admission_dropped = false;
        CHECK(classify_outcome(f) == Outcome::N6_QueueEvicted);
    }

    // P4: Local fallback queue drop/reject (N7).
    {
        FrameOutcomeFacts f;
        f.local_queue_dropped_or_rejected = true;
        f.path = ExecutionPath::Local;
        CHECK(classify_outcome(f) == Outcome::N7_LocalQueueDropOrReject);
    }

    // P5: Late remote completion within horizon -> N4 (never C1).
    {
        FrameOutcomeFacts f;
        f.path = ExecutionPath::Remote;
        f.completed = true;
        f.completion_time_s = 5.001;
        f.deadline_s = 5.0;
        CHECK(classify_outcome(f) == Outcome::N4_DeadlineMissRemote);
    }

    // P5: Retry exhaustion <= deadline beats N4; > deadline loses to N4.
    {
        FrameOutcomeFacts f;
        f.path = ExecutionPath::Remote;
        f.retry_exhausted = true;
        f.deadline_s = 4.0;
        f.retry_exhaust_time_s = 4.0;
        CHECK(classify_outcome(f) == Outcome::N3_RetryExhausted);

        f.retry_exhaust_time_s = 4.0001;
        CHECK(classify_outcome(f) == Outcome::N4_DeadlineMissRemote);
    }

    // P6: In-flight past horizon with deadline > horizon -> R, not N4.
    //     In-flight past horizon with deadline <= horizon -> N4, not R.
    {
        FrameOutcomeFacts f;
        f.path = ExecutionPath::Remote;
        f.completed = false;
        f.deadline_s = 10.5;
        CHECK(classify_outcome(f) == Outcome::R_ResidualInHorizon);

        f.deadline_s = 10.0;
        CHECK(classify_outcome(f) == Outcome::N4_DeadlineMissRemote);
    }

    // Write-once guard prevents double-counting or overwriting outcomes.
    {
        offload::OutcomeLedger ledger;
        CHECK(ledger.register_generated(1, 0.5));
        CHECK(ledger.record_outcome(1, Outcome::C1_CompletedRemoteOnTime));
        CHECK(!ledger.record_outcome(1, Outcome::N4_DeadlineMissRemote));
        CHECK(ledger.count(Outcome::C1_CompletedRemoteOnTime) == 1);
        CHECK(ledger.count(Outcome::N4_DeadlineMissRemote) == 0);
        CHECK(ledger.invariant_holds());
    }

    return EXIT_SUCCESS;
}
