#pragma once

#include <cstdint>

namespace offload {

// Deterministic, policy-independent lookup key for a single chunk transmission attempt.
struct AttemptKey {
    std::uint64_t seed{};
    std::uint64_t frame_id{};
    std::uint32_t chunk_index{};
    std::uint32_t attempt{};

    bool operator==(const AttemptKey& other) const noexcept {
        return seed == other.seed &&
               frame_id == other.frame_id &&
               chunk_index == other.chunk_index &&
               attempt == other.attempt;
    }

    bool operator!=(const AttemptKey& other) const noexcept {
        return !(*this == other);
    }
};

// Non-cryptographic, stateless keyed oracle using domain-separated SplitMix64 mixing
// (Steele, Lea, & Flood, OOPSLA 2014). Guarantees identical channel outcomes for the
// same AttemptKey across modes and independent of prior drops/retries.
class DeterministicChannelOracle {
public:
    static constexpr std::uint64_t splitmix64(std::uint64_t x) noexcept {
        x += 0x9E3779B97F4A7C15ULL;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
        return x ^ (x >> 31);
    }

    static std::uint64_t hash_key(const AttemptKey& key) noexcept;
    static double uniform01(const AttemptKey& key) noexcept;
    static bool is_lost(const AttemptKey& key, double loss_probability) noexcept;
};

}  // namespace offload
