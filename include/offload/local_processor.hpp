#pragma once

#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"

namespace offload {

struct LocalResult {
    OutcomeCode outcome{OutcomeCode::N4LocalLate};
    double finish_time_s{};
};

// Serial local fallback. One event at a time.
//   C2: finishes on or before the deadline
//   N4: processing starts in time but finishes after the deadline
//   N5: the serial processor is still busy at/after the deadline, so
//       processing cannot start in time
class LocalProcessor {
public:
    LocalProcessor() = default;

    LocalResult run(const Event& event,
                    const TimingEstimates& estimates,
                    double now_s);

    double busy_until_s() const;
    void reset();

private:
    double busy_until_s_{0.0};
};

}  // namespace offload
