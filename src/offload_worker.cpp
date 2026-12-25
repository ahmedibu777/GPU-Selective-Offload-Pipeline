#include "offload/offload_worker.hpp"

#include <algorithm>
#include <cmath>

namespace offload {

OffloadWorker::OffloadWorker(double simulated_link_mbps,
                             std::uint64_t seed,
                             double packet_loss_percent)
    : simulated_link_mbps_{simulated_link_mbps},
      seed_{seed},
      packet_loss_percent_{packet_loss_percent} {
    if (simulated_link_mbps_ <= 0.0) {
        simulated_link_mbps_ = 1.0;
    }
}

double OffloadWorker::transmission_time_s(std::size_t bytes) const {
    const double bits = static_cast<double>(bytes) * 8.0;
    const double bits_per_second = simulated_link_mbps_ * 1'000'000.0;
    return bits / bits_per_second;
}

void OffloadWorker::emit_chunk(const PendingEvent& pending,
                               std::size_t chunk_bytes,
                               double current_time_s) {
    metrics_.bytes_sent += chunk_bytes;

    const double completion_time =
        current_time_s + transmission_time_s(chunk_bytes);

    if (completion_time > pending.event.deadline_s) {
        ++metrics_.deadline_misses;
    }
}

bool OffloadWorker::enqueue(const Event& event) {
    if (event.payload.empty()) {
        return false;
    }

    PendingEvent pending;
    pending.event = event;
    pending.ready_time_s = event.created_at_s;

    pending_.push_back(pending);
    metrics_.bytes_generated += event.payload.size();
    ++metrics_.events_selected;
    ++metrics_.frames_seen;

    return true;
}

OffloadMetrics OffloadWorker::drain(double current_time_s) {
    std::sort(pending_.begin(), pending_.end(),
              [](const PendingEvent& lhs, const PendingEvent& rhs) {
                  if (lhs.event.scheduling_priority !=
                      rhs.event.scheduling_priority) {
                      return lhs.event.scheduling_priority >
                             rhs.event.scheduling_priority;
                  }
                  return lhs.event.created_at_s < rhs.event.created_at_s;
              });

    double transmit_time = current_time_s;

    for (const PendingEvent& pending : pending_) {
        std::size_t remaining = pending.event.payload.size();

        while (remaining > 0) {
            const std::size_t chunk_bytes =
                std::min(remaining, kMaxChunkBytes);

            emit_chunk(pending, chunk_bytes, transmit_time);
            transmit_time += transmission_time_s(chunk_bytes);
            remaining -= chunk_bytes;
        }
    }

    busy_until_s_ = transmit_time;
    pending_.clear();
    return metrics_;
}

DispatchResult OffloadWorker::dispatch(const Event& event,
                                       const TimingEstimates& estimates,
                                       double now_s) {
    DispatchResult result;
    result.finish_time_s = now_s;

    if (event.payload.empty()) {
        result.outcome = OutcomeCode::N3OffloadFailed;
        return result;
    }

    const double link_mbps =
        estimates.link_mbps > 0.0 ? estimates.link_mbps : simulated_link_mbps_;
    const double return_delay_s =
        estimates.return_delay_s >= 0.0 ? estimates.return_delay_s : 0.0;
    const double ack_timeout_s =
        estimates.ack_timeout_s > 0.0 ? estimates.ack_timeout_s : kAckTimeoutS;
    const double remote_s =
        estimates.remote_processing_s >= 0.0 ? estimates.remote_processing_s
                                             : 0.0;

    double now = std::max(now_s, busy_until_s_);
    std::size_t remaining = event.payload.size();
    std::uint32_t chunk_index = 0;
    bool failed = false;

    metrics_.bytes_generated += event.payload.size();
    ++metrics_.events_selected;
    ++metrics_.frames_seen;

    while (remaining > 0 && !failed) {
        const std::size_t chunk_bytes = std::min(remaining, kMaxChunkBytes);
        const double tx_s =
            (static_cast<double>(chunk_bytes) * 8.0) / (link_mbps * 1'000'000.0);
        bool acked = false;

        for (std::uint32_t attempt = 0; attempt < kMaxAttempts; ++attempt) {
            now += tx_s;
            result.bytes_sent += chunk_bytes;
            metrics_.bytes_sent += chunk_bytes;
            ++result.attempts_used;

            const AttemptKey key{seed_, event.frame_id, chunk_index, attempt};
            if (chunk_acked(key)) {
                now += return_delay_s;
                acked = true;
                break;
            }
            now += ack_timeout_s;
        }

        if (!acked) {
            failed = true;
            break;
        }

        remaining -= chunk_bytes;
        ++chunk_index;
    }

    if (!failed) {
        now += remote_s;
    }

    result.finish_time_s = now;
    busy_until_s_ = now;

    if (failed) {
        result.outcome = OutcomeCode::N3OffloadFailed;
        ++metrics_.deadline_misses;
        return result;
    }

    if (result.finish_time_s <= event.deadline_s) {
        result.outcome = OutcomeCode::C1OnTimeRemote;
    } else {
        result.outcome = OutcomeCode::N2RemoteLate;
        ++metrics_.deadline_misses;
    }
    return result;
}

bool OffloadWorker::chunk_acked(const AttemptKey& key) const {
    return attempt_succeeds(key, packet_loss_percent_);
}

const OffloadMetrics& OffloadWorker::metrics() const {
    return metrics_;
}

double OffloadWorker::busy_until_s() const {
    return busy_until_s_;
}

void OffloadWorker::set_seed(std::uint64_t seed) {
    seed_ = seed;
}

void OffloadWorker::set_packet_loss_percent(double packet_loss_percent) {
    packet_loss_percent_ = packet_loss_percent;
}

}  // namespace offload
