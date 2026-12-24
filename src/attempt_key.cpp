#include "offload/attempt_key.hpp"

#include <cmath>

namespace offload {

std::uint64_t DeterministicChannelOracle::hash_key(const AttemptKey& key) noexcept {
    // Domain-separated sequential mixing prevents algebraic cancellation between
    // (seed, frame_id) and (chunk_index, attempt).
    constexpr std::uint64_t kSeedDomain = 0xD1B54A32D192ED03ULL;
    constexpr std::uint64_t kFrameDomain = 0x94D049BB133111EBULL;
    constexpr std::uint64_t kChunkAttemptDomain = 0xBF58476D1CE4E5B9ULL;

    std::uint64_t h = splitmix64(key.seed ^ kSeedDomain);
    h = splitmix64(h ^ splitmix64(key.frame_id ^ kFrameDomain));
    const std::uint64_t packed =
        (static_cast<std::uint64_t>(key.chunk_index) << 32) |
        static_cast<std::uint64_t>(key.attempt);
    h = splitmix64(h ^ splitmix64(packed ^ kChunkAttemptDomain));
    return h;
}

double DeterministicChannelOracle::uniform01(const AttemptKey& key) noexcept {
    // Top 53 bits scaled by 2^-53 produce an exact, portable [0.0, 1.0) IEEE 754 double,
    // avoiding cross-STL drift in std::uniform_real_distribution.
    constexpr double kInv2Pow53 = 1.0 / 9007199254740992.0;
    const std::uint64_t bits53 = hash_key(key) >> 11;
    return static_cast<double>(bits53) * kInv2Pow53;
}

bool DeterministicChannelOracle::is_lost(const AttemptKey& key,
                                         double loss_probability) noexcept {
    if (!std::isfinite(loss_probability) || loss_probability <= 0.0) {
        return false;
    }
    if (loss_probability >= 1.0) {
        return true;
    }
    return uniform01(key) < loss_probability;
}

}  // namespace offload
