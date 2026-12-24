#include <cstdlib>

#include "offload/common/types.hpp"
#include "offload/local_processor.hpp"
#include "offload/outcome.hpp"
#include "offload/outcome_audit.hpp"
#include "offload/priority_queue.hpp"
#include "offload/safety_guard.hpp"
#include "test_check.hpp"

int main() {
    using offload::OutcomeCode;

    CHECK(offload::outcome_name(OutcomeCode::C1OnTimeRemote)[0] == 'C');
    CHECK(offload::locked_outcome_name(OutcomeCode::N1LateAtScheduling)[1] == '1');
    CHECK(offload::locked_outcome_name(OutcomeCode::N8GuardRejectedNoFallback)[1] ==
          '8');
    CHECK(offload::locked_outcome_name(OutcomeCode::RAdmissionRejected)[0] == 'R');

    offload::Event event;
    event.frame_id = 1;
    event.deadline_s = 1.0;
    event.payload.assign(1024, 1);

    offload::TimingEstimates estimates;
    estimates.link_mbps = 50.0;
    estimates.remote_processing_s = 0.005;
    estimates.return_delay_s = 0.010;
    estimates.local_processing_s = 0.020;
    estimates.valid = true;

    offload::SafetyGuard guard;
    const auto reachable = guard.check(event, estimates, 0.0);
    CHECK(reachable.reachable);

    estimates.valid = false;
    const auto invalid = guard.check(event, estimates, 0.0);
    CHECK(!invalid.reachable);
    estimates.valid = true;

    event.deadline_s = 0.001;
    const auto tight = guard.check(event, estimates, 0.0);
    CHECK(!tight.reachable);

    event.deadline_s = 0.050;
    offload::LocalProcessor local;
    const auto first = local.run(event, estimates, 0.0);
    CHECK(first.outcome == OutcomeCode::C2OnTimeLocal);

    event.deadline_s = 0.010;
    const auto late_start = local.run(event, estimates, 0.0);
    CHECK(late_start.outcome == OutcomeCode::N5LocalBusyPastDeadline);

    offload::LocalProcessor local2;
    estimates.local_processing_s = 0.040;
    event.deadline_s = 0.020;
    const auto started_late_finish = local2.run(event, estimates, 0.0);
    CHECK(started_late_finish.outcome == OutcomeCode::N4LocalLate);

    offload::PriorityQueue queue(1);
    offload::Event low;
    low.frame_id = 10;
    low.scheduling_priority = 1.0;
    low.payload.assign(8, 1);
    offload::Event high;
    high.frame_id = 11;
    high.scheduling_priority = 5.0;
    high.payload.assign(8, 2);
    offload::Event mid;
    mid.frame_id = 12;
    mid.scheduling_priority = 2.0;
    mid.payload.assign(8, 3);

    CHECK(queue.admit(low) == offload::AdmitResult::Admitted);
    CHECK(queue.admit(high) == offload::AdmitResult::AdmittedAfterEviction);
    CHECK(queue.last_evicted().has_value());
    CHECK(queue.last_evicted()->frame_id == 10);
    CHECK(queue.admit(mid) == offload::AdmitResult::Rejected);

    offload::OutcomeAudit audit;
    CHECK(audit.record(1, OutcomeCode::N1LateAtScheduling));
    CHECK(audit.record(2, OutcomeCode::C1OnTimeRemote));
    CHECK(audit.invariant_holds(2));
    CHECK(!audit.record(1, OutcomeCode::C1OnTimeRemote));
    CHECK(audit.counts().generated() == 2);

    return EXIT_SUCCESS;
}
