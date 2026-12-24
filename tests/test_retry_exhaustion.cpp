#include <cstdint>
#include <cstdlib>

#include "offload/attempt_key.hpp"
#include "offload/outcome.hpp"
#include "test_check.hpp"

namespace {

// Simulates sequential chunk retries under a caller-supplied attempt-loss predicate.
template <typename LossFn>
offload::Outcome simulate_remote_retries(std::uint64_t seed,
                                         std::uint64_t frame_id,
                                         std::uint32_t num_chunks,
                                         std::uint32_t max_attempts,
                                         double start_time_s,
                                         double per_attempt_time_s,
                                         double deadline_s,
                                         double horizon_s,
                                         LossFn&& is_attempt_lost) {
    double now_s = start_time_s;
    offload::FrameOutcomeFacts f;
    f.path = offload::ExecutionPath::Remote;
    f.deadline_s = deadline_s;
    f.horizon_s = horizon_s;

    for (std::uint32_t ch = 0; ch < num_chunks; ++ch) {
        bool chunk_acked = false;
        for (std::uint32_t att = 0; att < max_attempts; ++att) {
            now_s += per_attempt_time_s;
            if (now_s > horizon_s) {
                // Still in flight when the 10 s horizon closes.
                return offload::classify_outcome(f);
            }
            const offload::AttemptKey key{seed, frame_id, ch, att};
            if (!is_attempt_lost(key)) {
                chunk_acked = true;
                break;
            }
        }
        if (!chunk_acked) {
            f.retry_exhausted = true;
            f.retry_exhaust_time_s = now_s;
            return offload::classify_outcome(f);
        }
    }

    f.completed = true;
    f.completion_time_s = now_s;
    return offload::classify_outcome(f);
}

}  // namespace

int main() {
    constexpr std::uint64_t kSeed = 101;
    constexpr std::uint32_t kMaxAttempts = 3;
    constexpr double kH = offload::kPhase6HorizonS;

    // 1. All 3 attempts lost, t_exhaust = 1.30 s < deadline 2.00 s -> N3.
    {
        const auto o = simulate_remote_retries(
            kSeed, 10, 1, kMaxAttempts, 1.0, 0.1, 2.0, kH,
            [](const offload::AttemptKey&) { return true; });
        CHECK(o == offload::Outcome::N3_RetryExhausted);
    }

    // 2. Exact boundary tie: t_exhaust == deadline (1.30 s == 1.30 s) -> N3.
    {
        const auto o = simulate_remote_retries(
            kSeed, 11, 1, kMaxAttempts, 1.0, 0.1, 1.3, kH,
            [](const offload::AttemptKey&) { return true; });
        CHECK(o == offload::Outcome::N3_RetryExhausted);
    }

    // 3. Final retry finishes strictly AFTER deadline (1.30 s > 1.25 s) -> N4, NOT N3.
    {
        const auto o = simulate_remote_retries(
            kSeed, 12, 1, kMaxAttempts, 1.0, 0.1, 1.25, kH,
            [](const offload::AttemptKey&) { return true; });
        CHECK(o == offload::Outcome::N4_DeadlineMissRemote);
    }

    // 4. Succeeds on final allowed attempt (attempt 2) <= deadline -> C1 (NOT N3).
    {
        const auto o = simulate_remote_retries(
            kSeed, 13, 1, kMaxAttempts, 1.0, 0.1, 1.3, kH,
            [](const offload::AttemptKey& k) { return k.attempt < 2; });
        CHECK(o == offload::Outcome::C1_CompletedRemoteOnTime);
    }

    // 5. Succeeds on final allowed attempt, but > deadline -> N4.
    {
        const auto o = simulate_remote_retries(
            kSeed, 14, 1, kMaxAttempts, 1.0, 0.1, 1.25, kH,
            [](const offload::AttemptKey& k) { return k.attempt < 2; });
        CHECK(o == offload::Outcome::N4_DeadlineMissRemote);
    }

    // 6. Multi-chunk: chunk 0 succeeds on retry 1, chunk 1 exhausts all retries <= deadline -> N3.
    {
        const auto o = simulate_remote_retries(
            kSeed, 15, 2, kMaxAttempts, 1.0, 0.05, 2.0, kH,
            [](const offload::AttemptKey& k) {
                return (k.chunk_index == 0) ? (k.attempt < 1) : true;
            });
        CHECK(o == offload::Outcome::N3_RetryExhausted);
    }

    // 7. Retries still in-flight at 10.0 s horizon with deadline > 10.0 s -> R.
    {
        const auto o = simulate_remote_retries(
            kSeed, 16, 1, kMaxAttempts, 9.85, 0.1, 10.5, kH,
            [](const offload::AttemptKey&) { return true; });
        CHECK(o == offload::Outcome::R_ResidualInHorizon);
    }

    return EXIT_SUCCESS;
}
