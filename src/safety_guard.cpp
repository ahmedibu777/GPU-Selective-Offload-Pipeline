#include "offload/safety_guard.hpp"

#include <cmath>

namespace offload {

std::size_t SafetyGuard::chunk_count(std::size_t payload_bytes) {
    if (payload_bytes == 0) {
        return 0;
    }
    return (payload_bytes - 1U) / kMaxChunkBytes + 1U;
}

double SafetyGuard::transmission_time_s(std::size_t payload_bytes,
                                        double link_mbps) {
    if (payload_bytes == 0 || !std::isfinite(link_mbps) || link_mbps <= 0.0) {
        return 0.0;
    }
    const double bits = static_cast<double>(payload_bytes) * 8.0;
    return bits / (link_mbps * 1'000'000.0);
}

GuardResult SafetyGuard::check(const Event& event,
                               const TimingEstimates& estimates,
                               double now_s) const {
    GuardResult result;
    result.remaining_slack_s = event.deadline_s - now_s;

    const bool invalid =
        !estimates.valid || event.payload.empty() ||
        !std::isfinite(estimates.link_mbps) || estimates.link_mbps <= 0.0 ||
        !std::isfinite(estimates.remote_processing_s) ||
        estimates.remote_processing_s < 0.0 ||
        !std::isfinite(estimates.return_delay_s) ||
        estimates.return_delay_s < 0.0 || !std::isfinite(now_s) ||
        !std::isfinite(event.deadline_s);

    if (invalid || result.remaining_slack_s <= 0.0) {
        result.reachable = false;
        return result;
    }

    const std::size_t n_chunks = chunk_count(event.payload.size());
    const double t_tx =
        transmission_time_s(event.payload.size(), estimates.link_mbps);
    const double required = t_tx + estimates.remote_processing_s +
                            static_cast<double>(n_chunks) * estimates.return_delay_s;
    result.estimated_completion_s = now_s + required;
    result.reachable = std::isfinite(required) && required <= result.remaining_slack_s;
    return result;
}

}  // namespace offload
