#pragma once

#include <cstddef>
#include <cstdint>

namespace offload {

enum class GuardRejectReason : std::uint8_t {
    None = 0,
    InvalidInput = 1,
    ZeroOrNegativeSlack = 2,
    InsufficientBudget = 3
};

struct SafetyGuardConfig {
    std::size_t max_chunk_bytes{64 * 1024};
    double bandwidth_mbps{8.0};
    double t_remote_s{0.0};
    double t_ret_s{0.0};
};

struct SafetyGuardDecision {
    bool feasible{false};
    std::size_t num_chunks{0};
    double t_tx_s{0.0};
    double t_remote_s{0.0};
    double t_ret_total_s{0.0};
    double required_time_s{0.0};
    double remaining_slack_s{0.0};
    GuardRejectReason reason{GuardRejectReason::InvalidInput};
};

// Stateless admission guard:
//   admissible  iff  T_tx + T_remote + N_chunks * T_ret <= D_i
// No mutable state, no clock reads, no queue inspection, no RNG consumption.
class SafetyGuard {
public:
    SafetyGuard() = default;

    static std::size_t compute_num_chunks(std::size_t payload_bytes,
                                          std::size_t max_chunk_bytes) noexcept;

    static SafetyGuardDecision evaluate(std::size_t payload_bytes,
                                        double remaining_slack_s,
                                        const SafetyGuardConfig& config) noexcept;
};

}  // namespace offload
