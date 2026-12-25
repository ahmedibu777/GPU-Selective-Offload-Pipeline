#include "offload/local_processor.hpp"

#include <algorithm>
#include <cmath>

namespace offload {

LocalResult LocalProcessor::run(const Event& event,
                                const TimingEstimates& estimates,
                                double now_s) {
    LocalResult result;
    result.finish_time_s = now_s;

    const bool invalid =
        event.payload.empty() || !estimates.valid ||
        !std::isfinite(estimates.local_processing_s) ||
        estimates.local_processing_s < 0.0 || !std::isfinite(now_s) ||
        !std::isfinite(event.deadline_s);

    if (invalid) {
        result.outcome = OutcomeCode::N4LocalLate;
        return result;
    }

    const double start_time_s = std::max(now_s, busy_until_s_);
    if (start_time_s > event.deadline_s) {
        result.outcome = OutcomeCode::N5LocalBusyPastDeadline;
        result.finish_time_s = start_time_s;
        return result;
    }

    const double finish_time_s = start_time_s + estimates.local_processing_s;
    busy_until_s_ = finish_time_s;
    result.finish_time_s = finish_time_s;
    result.outcome = finish_time_s <= event.deadline_s
                         ? OutcomeCode::C2OnTimeLocal
                         : OutcomeCode::N4LocalLate;
    return result;
}

double LocalProcessor::busy_until_s() const {
    return busy_until_s_;
}

void LocalProcessor::reset() {
    busy_until_s_ = 0.0;
}

}  // namespace offload
