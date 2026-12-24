#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <unordered_map>

namespace offload {

constexpr double kPhase6HorizonS = 10.0;

enum class Outcome : std::uint8_t {
    C1_CompletedRemoteOnTime = 0,
    C2_CompletedLocalOnTime  = 1,
    N1_GuardRejectedNoFallback = 2,
    N2_QueueAdmissionDrop    = 3,
    N3_RetryExhausted        = 4,
    N4_DeadlineMissRemote    = 5,
    N5_DeadlineMissLocal     = 6,
    N6_QueueEvicted          = 7,
    N7_LocalQueueDropOrReject = 8,
    N8_SelectorFilteredOut   = 9,
    R_ResidualInHorizon      = 10,
    Count                    = 11
};

enum class ExecutionPath : std::uint8_t {
    None = 0,
    Remote = 1,
    Local = 2
};

// All facts known about a generated frame (arrival_time_s < horizon_s) at horizon close.
struct FrameOutcomeFacts {
    bool selector_filtered_out{false};
    bool guard_rejected_no_fallback{false};
    bool queue_admission_dropped{false};
    bool queue_evicted{false};
    bool local_queue_dropped_or_rejected{false};

    ExecutionPath path{ExecutionPath::None};
    double deadline_s{0.0};
    double horizon_s{kPhase6HorizonS};

    bool completed{false};
    double completion_time_s{std::numeric_limits<double>::infinity()};

    bool retry_exhausted{false};
    double retry_exhaust_time_s{std::numeric_limits<double>::infinity()};
};

// Pure precedence classifier. Implements rules P1 -> P6 verbatim.
inline Outcome classify_outcome(const FrameOutcomeFacts& f) noexcept {
    if (f.selector_filtered_out) {
        return Outcome::N8_SelectorFilteredOut;
    }
    if (f.guard_rejected_no_fallback) {
        return Outcome::N1_GuardRejectedNoFallback;
    }
    if (f.queue_admission_dropped) {
        return Outcome::N2_QueueAdmissionDrop;
    }
    if (f.queue_evicted) {
        return Outcome::N6_QueueEvicted;
    }
    if (f.local_queue_dropped_or_rejected) {
        return Outcome::N7_LocalQueueDropOrReject;
    }

    if (f.path == ExecutionPath::Remote) {
        if (f.retry_exhausted) {
            if (f.retry_exhaust_time_s <= f.deadline_s) {
                return (f.retry_exhaust_time_s <= f.horizon_s)
                    ? Outcome::N3_RetryExhausted
                    : Outcome::R_ResidualInHorizon;
            }
            // Retry exhaustion happened strictly after deadline -> N4 if deadline in horizon.
            return (f.deadline_s <= f.horizon_s)
                ? Outcome::N4_DeadlineMissRemote
                : Outcome::R_ResidualInHorizon;
        }
        if (f.completed) {
            if (f.completion_time_s <= f.horizon_s) {
                return (f.completion_time_s <= f.deadline_s)
                    ? Outcome::C1_CompletedRemoteOnTime
                    : Outcome::N4_DeadlineMissRemote;
            }
            // Completed strictly after horizon: N4 if deadline expired inside horizon, else R.
            return (f.deadline_s <= f.horizon_s)
                ? Outcome::N4_DeadlineMissRemote
                : Outcome::R_ResidualInHorizon;
        }
        // Still pending or chunk in-flight at horizon close.
        return (f.deadline_s <= f.horizon_s)
            ? Outcome::N4_DeadlineMissRemote
            : Outcome::R_ResidualInHorizon;
    }

    if (f.path == ExecutionPath::Local) {
        if (f.completed) {
            if (f.completion_time_s <= f.horizon_s) {
                return (f.completion_time_s <= f.deadline_s)
                    ? Outcome::C2_CompletedLocalOnTime
                    : Outcome::N5_DeadlineMissLocal;
            }
            return (f.deadline_s <= f.horizon_s)
                ? Outcome::N5_DeadlineMissLocal
                : Outcome::R_ResidualInHorizon;
        }
        return (f.deadline_s <= f.horizon_s)
            ? Outcome::N5_DeadlineMissLocal
            : Outcome::R_ResidualInHorizon;
    }

    // Pending without an assigned execution path at horizon close.
    return Outcome::R_ResidualInHorizon;
}

// Write-once outcome ledger enforcing C1 + C2 + N1..N8 + R == generated.
class OutcomeLedger {
public:
    bool register_generated(std::uint64_t frame_id, double arrival_time_s,
                            double horizon_s = kPhase6HorizonS) {
        // Generation window is half-open [0, horizon_s).
        if (arrival_time_s < 0.0 || arrival_time_s >= horizon_s) {
            return false;
        }
        const auto [it, inserted] = records_.emplace(frame_id, Record{false, Outcome::R_ResidualInHorizon});
        if (!inserted) {
            return false;
        }
        ++generated_;
        return true;
    }

    bool record_outcome(std::uint64_t frame_id, Outcome outcome) {
        auto it = records_.find(frame_id);
        if (it == records_.end() || it->second.finalized) {
            return false;
        }
        it->second.finalized = true;
        it->second.outcome = outcome;
        ++counts_[static_cast<std::size_t>(outcome)];
        return true;
    }

    std::uint64_t count(Outcome outcome) const noexcept {
        return counts_[static_cast<std::size_t>(outcome)];
    }

    std::uint64_t generated() const noexcept { return generated_; }

    std::uint64_t accounted_total() const noexcept {
        std::uint64_t sum = 0;
        for (std::uint64_t c : counts_) {
            sum += c;
        }
        return sum;
    }

    bool invariant_holds() const noexcept {
        return accounted_total() == generated_;
    }

    double dcr() const noexcept {
        if (generated_ == 0) {
            return 0.0;
        }
        const std::uint64_t completed =
            count(Outcome::C1_CompletedRemoteOnTime) +
            count(Outcome::C2_CompletedLocalOnTime);
        return static_cast<double>(completed) / static_cast<double>(generated_);
    }

private:
    struct Record {
        bool finalized{false};
        Outcome outcome{Outcome::R_ResidualInHorizon};
    };

    std::unordered_map<std::uint64_t, Record> records_;
    std::array<std::uint64_t, static_cast<std::size_t>(Outcome::Count)> counts_{};
    std::uint64_t generated_{0};
};

}  // namespace offload
