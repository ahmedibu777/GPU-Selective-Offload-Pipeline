#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>

namespace offload {

struct LocalProcessorConfig {
    double base_service_time_s{0.0};
    double per_byte_time_s{0.0};
    std::size_t queue_capacity{0};  // 0 = direct serial execution (no waiting queue limit)
};

struct LocalJob {
    std::uint64_t frame_id{};
    double arrival_time_s{};
    double deadline_s{};
    std::size_t payload_bytes{};
};

struct LocalJobResult {
    std::uint64_t frame_id{};
    bool admitted{false};
    bool invalid_input{false};
    double start_time_s{0.0};
    double service_time_s{0.0};
    double completion_time_s{0.0};
    double deadline_s{0.0};
};

// Serial, non-preemptive FIFO local CPU fallback model.
// - If queue_capacity > 0, jobs waiting past queue_capacity are rejected at arrival (N7).
// - Rejected jobs never advance busy_until_s_.
class LocalProcessor {
public:
    explicit LocalProcessor(const LocalProcessorConfig& config);

    LocalJobResult submit(const LocalJob& job);
    void reset() noexcept;

    double busy_until_s() const noexcept;
    std::uint64_t admitted_count() const noexcept;
    std::uint64_t rejected_count() const noexcept;

private:
    double compute_service_time_s(std::size_t payload_bytes) const noexcept;
    void retire_finished(double arrival_time_s);

    LocalProcessorConfig config_;
    double busy_until_s_{0.0};
    std::deque<double> active_completion_times_;
    std::uint64_t admitted_count_{0};
    std::uint64_t rejected_count_{0};
};

}  // namespace offload
