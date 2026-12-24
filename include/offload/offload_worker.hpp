#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "offload/attempt_key.hpp"
#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"

namespace offload {

struct DispatchResult {
    OutcomeCode outcome{OutcomeCode::N3OffloadFailed};
    std::uint64_t bytes_sent{};
    std::uint32_t attempts_used{};
    double finish_time_s{};
};

class OffloadWorker {
public:
    static constexpr std::size_t kMaxChunkBytes = offload::kMaxChunkBytes;
    static constexpr double kAckTimeoutS = offload::kAckTimeoutS;
    static constexpr std::uint32_t kMaxAttempts = offload::kMaxAttempts;

    explicit OffloadWorker(double simulated_link_mbps,
                           std::uint64_t seed = 0,
                           double packet_loss_percent = 0.0);

    bool enqueue(const Event& event);
    OffloadMetrics drain(double current_time_s);

    // Phase 6 chunked dispatch with 100 ms ACK timeout, max 3 attempts, and
    // the keyed AttemptKey oracle. Existing drain() remains until the
    // pipeline rewrite lands.
    DispatchResult dispatch(const Event& event,
                            const TimingEstimates& estimates,
                            double now_s);

    const OffloadMetrics& metrics() const;
    double busy_until_s() const;
    void set_seed(std::uint64_t seed);
    void set_packet_loss_percent(double packet_loss_percent);

private:
    struct PendingEvent {
        Event event{};
        double ready_time_s{};
    };

    double transmission_time_s(std::size_t bytes) const;
    void emit_chunk(const PendingEvent& pending,
                    std::size_t chunk_bytes,
                    double current_time_s);
    bool chunk_acked(const AttemptKey& key) const;

    double simulated_link_mbps_;
    std::uint64_t seed_{};
    double packet_loss_percent_{};
    double busy_until_s_{0.0};
    std::vector<PendingEvent> pending_;
    OffloadMetrics metrics_{};
};

}  // namespace offload
