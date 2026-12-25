#include <cstdint>
#include <cstdlib>

#include "offload/common/types.hpp"
#include "offload/offload_worker.hpp"
#include "test_check.hpp"

int main() {
    offload::Event event;
    event.frame_id = 10;
    event.created_at_s = 0.0;
    event.deadline_s = 2.0;
    event.payload.assign(1024, 9);

    offload::TimingEstimates estimates;
    estimates.link_mbps = 50.0;
    estimates.ack_timeout_s = 0.100;
    estimates.return_delay_s = 0.010;
    estimates.remote_processing_s = 0.005;
    estimates.valid = true;

    {
        offload::OffloadWorker worker(50.0, 101, 100.0);
        const offload::DispatchResult result =
            worker.dispatch(event, estimates, 0.0);
        CHECK(result.outcome == offload::OutcomeCode::N3OffloadFailed);
        CHECK(result.attempts_used == offload::kMaxAttempts);
        CHECK(result.outcome != offload::OutcomeCode::N2RemoteLate);
    }

    {
        offload::OffloadWorker worker(50.0, 101, 0.0);
        event.deadline_s = 0.0001;
        const offload::DispatchResult result =
            worker.dispatch(event, estimates, 0.0);
        CHECK(result.outcome == offload::OutcomeCode::N2RemoteLate);
        CHECK(result.outcome != offload::OutcomeCode::N3OffloadFailed);
    }

    {
        offload::OffloadWorker worker(50.0, 101, 0.0);
        event.deadline_s = 2.0;
        const offload::DispatchResult result =
            worker.dispatch(event, estimates, 0.0);
        CHECK(result.outcome == offload::OutcomeCode::C1OnTimeRemote);
        CHECK(result.attempts_used >= 1);
        CHECK(result.attempts_used <= offload::kMaxAttempts);
    }

    {
        offload::OffloadWorker worker(50.0, 202, 100.0);
        event.frame_id = 11;
        event.payload.assign(200 * 1024, 3);
        event.deadline_s = 5.0;
        const offload::DispatchResult result =
            worker.dispatch(event, estimates, 0.0);
        CHECK(result.outcome == offload::OutcomeCode::N3OffloadFailed);
        CHECK(result.attempts_used == offload::kMaxAttempts);
    }

    return EXIT_SUCCESS;
}
