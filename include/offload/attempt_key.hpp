#pragma once

#include <cstdint>

namespace offload {

// Deterministic delivery-oracle key. Identical keys produce identical
// success/failure outcomes regardless of operating mode or call order.
struct AttemptKey {
    std::uint64_t seed{};
    std::uint64_t frame_id{};
    std::uint32_t chunk_index{};
    std::uint32_t attempt{};

    bool operator==(const AttemptKey& other) const {
        return seed == other.seed && frame_id == other.frame_id &&
               chunk_index == other.chunk_index && attempt == other.attempt;
    }

    bool operator!=(const AttemptKey& other) const { return !(*this == other); }
};

// Mixes the four key fields into a 64-bit oracle draw. Pure function.
std::uint64_t hash_attempt_key(const AttemptKey& key);

// Uniform draw in [0, 1) derived from hash_attempt_key.
double attempt_uniform01(const AttemptKey& key);

// Returns true when the keyed attempt is delivered. packet_loss_percent is
// in [0, 100]. A loss of 0 always succeeds; a loss of 100 always fails.
bool attempt_succeeds(const AttemptKey& key, double packet_loss_percent);

}  // namespace offload
