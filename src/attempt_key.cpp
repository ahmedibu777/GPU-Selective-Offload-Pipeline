#include "offload/attempt_key.hpp"

#include <cmath>

namespace offload {
namespace {

std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

}  // namespace

std::uint64_t hash_attempt_key(const AttemptKey& key) {
    constexpr std::uint64_t kSeedDomain = 0xD1B54A32D192ED03ULL;
    constexpr std::uint64_t kFrameDomain = 0x94D049BB133111EBULL;
    constexpr std::uint64_t kChunkAttemptDomain = 0xBF58476D1CE4E5B9ULL;

    std::uint64_t h = splitmix64(key.seed ^ kSeedDomain);
    h = splitmix64(h ^ splitmix64(key.frame_id ^ kFrameDomain));
    const std::uint64_t packed =
        (static_cast<std::uint64_t>(key.chunk_index) << 32) |
        static_cast<std::uint64_t>(key.attempt);
    return splitmix64(h ^ splitmix64(packed ^ kChunkAttemptDomain));
}

double attempt_uniform01(const AttemptKey& key) {
    constexpr double kInv2Pow53 = 1.0 / 9007199254740992.0;
    const std::uint64_t bits53 = hash_attempt_key(key) >> 11;
    return static_cast<double>(bits53) * kInv2Pow53;
}

bool attempt_succeeds(const AttemptKey& key, double packet_loss_percent) {
    if (!std::isfinite(packet_loss_percent) || packet_loss_percent <= 0.0) {
        return true;
    }
    if (packet_loss_percent >= 100.0) {
        return false;
    }
    const double loss_probability = packet_loss_percent / 100.0;
    return attempt_uniform01(key) >= loss_probability;
}

}  // namespace offload
