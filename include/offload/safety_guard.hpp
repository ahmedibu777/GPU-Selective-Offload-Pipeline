#pragma once

#include <cstddef>

#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"

namespace offload {

struct GuardResult {
    bool reachable{false};
    double estimated_completion_s{};
    double remaining_slack_s{};
};

// Stateless pre-dispatch reachability check:
//   T_tx + T_remote + N_chunks * T_ret <= D_i
// Invalid or missing estimates return unreachable.
class SafetyGuard {
public:
    SafetyGuard() = default;

    GuardResult check(const Event& event,
                      const TimingEstimates& estimates,
                      double now_s) const;

    static std::size_t chunk_count(std::size_t payload_bytes);
    static double transmission_time_s(std::size_t payload_bytes,
                                      double link_mbps);
};

}  // namespace offload
