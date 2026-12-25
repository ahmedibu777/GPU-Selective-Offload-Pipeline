#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>

#include "offload/attempt_key.hpp"
#include "offload/common/frame.hpp"
#include "offload/common/types.hpp"
#include "test_check.hpp"

namespace {

std::vector<offload::Frame> generate_stream(std::uint64_t seed, double horizon_s) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::uniform_int_distribution<std::size_t> size_dist(4096, 65536);

    std::vector<offload::Frame> frames;
    std::uint64_t id = 0;
    double t = 0.0;
    while (t < horizon_s) {
        offload::Frame frame;
        frame.frame_id = id++;
        frame.timestamp_s = t;
        frame.deadline_s = t + 0.05 + unit(rng) * 0.45;
        frame.rarity = unit(rng);
        frame.uncertainty = unit(rng);
        frame.criticality = unit(rng);
        frame.similarity_penalty = unit(rng) * 0.5;
        frame.payload.assign(size_dist(rng), 7);
        frames.push_back(std::move(frame));
        t += 0.1;
    }
    return frames;
}

bool frames_identical(const offload::Frame& a, const offload::Frame& b) {
    return a.frame_id == b.frame_id && a.timestamp_s == b.timestamp_s &&
           a.deadline_s == b.deadline_s && a.rarity == b.rarity &&
           a.uncertainty == b.uncertainty && a.criticality == b.criticality &&
           a.similarity_penalty == b.similarity_penalty &&
           a.payload.size() == b.payload.size();
}

}  // namespace

int main() {
    constexpr std::uint64_t kSeed = 101;
    constexpr double kLossPercent = 25.0;

    const auto fifo = generate_stream(kSeed, offload::kSimulationHorizonS);
    const auto guarded = generate_stream(kSeed, offload::kSimulationHorizonS);
    const auto nofallback = generate_stream(kSeed, offload::kSimulationHorizonS);

    CHECK(!fifo.empty());
    CHECK(fifo.size() == guarded.size());
    CHECK(fifo.size() == nofallback.size());
    for (std::size_t i = 0; i < fifo.size(); ++i) {
        CHECK(frames_identical(fifo[i], guarded[i]));
        CHECK(frames_identical(fifo[i], nofallback[i]));
    }

    for (std::uint32_t attempt = 0; attempt < 3; ++attempt) {
        const offload::AttemptKey dropped{kSeed, 3, 0, attempt};
        (void)offload::attempt_succeeds(dropped, kLossPercent);
    }

    for (std::uint64_t frame_id : {std::uint64_t{4}, std::uint64_t{17},
                                  std::uint64_t{50}}) {
        for (std::uint32_t chunk = 0; chunk < 4; ++chunk) {
            for (std::uint32_t attempt = 0; attempt < 3; ++attempt) {
                const offload::AttemptKey key_a{kSeed, frame_id, chunk, attempt};
                const offload::AttemptKey key_b{kSeed, frame_id, chunk, attempt};
                CHECK(offload::hash_attempt_key(key_a) ==
                      offload::hash_attempt_key(key_b));
                CHECK(offload::attempt_succeeds(key_a, kLossPercent) ==
                      offload::attempt_succeeds(key_b, kLossPercent));
            }
        }
    }

    const offload::AttemptKey k_base{kSeed, 1, 2, 0};
    const offload::AttemptKey k_swap{kSeed, 2, 1, 0};
    const offload::AttemptKey k_att1{kSeed, 1, 2, 1};
    const offload::AttemptKey k_seed{kSeed + 1, 1, 2, 0};
    CHECK(offload::hash_attempt_key(k_base) != offload::hash_attempt_key(k_swap));
    CHECK(offload::hash_attempt_key(k_base) != offload::hash_attempt_key(k_att1));
    CHECK(offload::hash_attempt_key(k_base) != offload::hash_attempt_key(k_seed));

    CHECK(offload::attempt_succeeds(k_base, 0.0));
    CHECK(!offload::attempt_succeeds(k_base, 100.0));

    return EXIT_SUCCESS;
}
