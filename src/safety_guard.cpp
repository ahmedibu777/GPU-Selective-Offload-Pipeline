#include "offload/safety_guard.hpp"

#include <cmath>

namespace offload {

std::size_t SafetyGuard::compute_num_chunks(std::size_t payload_bytes,
                                            std::size_t max_chunk_bytes) noexcept {
    if (payload_bytes == 0 || max_chunk_bytes == 0) {
        return 0;
    }
    // Overflow-safe integer ceiling division: ceil(payload_bytes / max_chunk_bytes)
    return (payload_bytes - 1U) / max_chunk_bytes + 1U;
}

SafetyGuardDecision SafetyGuard::evaluate(std::size_t payload_bytes,
                                          double remaining_slack_s,
                                          const SafetyGuardConfig& config) noexcept {
    SafetyGuardDecision d;
    d.remaining_slack_s = remaining_slack_s;
    d.t_remote_s = config.t_remote_s;

    const bool invalid_config =
        config.max_chunk_bytes == 0 ||
        !std::isfinite(config.bandwidth_mbps) || config.bandwidth_mbps <= 0.0 ||
        !std::isfinite(config.t_remote_s) || config.t_remote_s < 0.0 ||
        !std::isfinite(config.t_ret_s) || config.t_ret_s < 0.0 ||
        !std::isfinite(remaining_slack_s) ||
        payload_bytes == 0;

    if (invalid_config) {
        d.feasible = false;
        d.reason = GuardRejectReason::InvalidInput;
        return d;
    }

    if (remaining_slack_s <= 0.0) {
        d.feasible = false;
        d.reason = GuardRejectReason::ZeroOrNegativeSlack;
        return d;
    }

    const std::size_t n_chunks = compute_num_chunks(payload_bytes, config.max_chunk_bytes);
    const double bits = static_cast<double>(payload_bytes) * 8.0;
    const double bits_per_s = config.bandwidth_mbps * 1'000'000.0;
    const double t_tx_s = bits / bits_per_s;
    const double t_ret_total_s = static_cast<double>(n_chunks) * config.t_ret_s;
    const double required_time_s = t_tx_s + config.t_remote_s + t_ret_total_s;

    d.num_chunks = n_chunks;
    d.t_tx_s = t_tx_s;
    d.t_ret_total_s = t_ret_total_s;
    d.required_time_s = required_time_s;

    if (!std::isfinite(required_time_s)) {
        d.feasible = false;
        d.reason = GuardRejectReason::InvalidInput;
        return d;
    }

    // Exact locked inequality: T_tx + T_remote + N_chunks * T_ret <= D_i
    if (required_time_s <= remaining_slack_s) {
        d.feasible = true;
        d.reason = GuardRejectReason::None;
    } else {
        d.feasible = false;
        d.reason = GuardRejectReason::InsufficientBudget;
    }

    return d;
}

}  // namespace offload
