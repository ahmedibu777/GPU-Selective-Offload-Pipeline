#include <cstdint>
#include <cstdlib>
#include <random>
#include <vector>

#include "offload/attempt_key.hpp"
#include "offload/common/frame.hpp"
#include "offload/outcome.hpp"
#include "test_check.hpp"

namespace {

std::vector<offload::Frame> generate_stream(std::uint64_t seed, double horizon_s) {
    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::uniform_int_distribution<std::size_t> size_dist(4096, 262144);
    std::uniform_int_distribution<int> type_dist(1, 3);

    std::vector<offload::Frame> frames;
    std::uint64_t id = 0;
    double t = 0.0;

    while (t < horizon_s) {
        offload::Frame frame;
        frame.frame_id = id++;
        frame.timestamp_s = t;
        frame.event_type = static_cast<offload::EventType>(type_dist(rng));
        frame.priority = static_cast<std::uint8_t>(frame.event_type);
        frame.rarity = unit(rng);
        frame.uncertainty = unit(rng);
        frame.criticality = unit(rng);
        frame.similarity_penalty = unit(rng) * 0.5;
        frame.remaining_slack_s = 0.05 + unit(rng) * 0.45;
        frame.data_size_bytes = size_dist(rng);
        frames.push_back(frame);
        t += 0.1;
    }
    return frames;
}

bool frames_identical(const offload::Frame& a, const offload::Frame& b) noexcept {
    return a.frame_id == b.frame_id &&
           a.timestamp_s == b.timestamp_s &&
           a.event_type == b.event_type &&
           a.priority == b.priority &&
           a.rarity == b.rarity &&
           a.uncertainty == b.uncertainty &&
           a.criticality == b.criticality &&
           a.similarity_penalty == b.similarity_penalty &&
           a.remaining_slack_s == b.remaining_slack_s &&
           (a.timestamp_s + a.remaining_slack_s) == (b.timestamp_s + b.remaining_slack_s) &&
           a.data_size_bytes == b.data_size_bytes;
}

}  // namespace

int main() {
    constexpr std::uint64_t kSeed = 101;
    constexpr double kLossProb = 0.25;

    const auto fifo_stream = generate_stream(kSeed, offload::kPhase6HorizonS);
    const auto gsp_stream = generate_stream(kSeed, offload::kPhase6HorizonS);

    // 1. Exact frame-count and field-by-field identity across operating modes.
    CHECK(!fifo_stream.empty());
    CHECK(fifo_stream.size() == gsp_stream.size());
    for (std::size_t i = 0; i < fifo_stream.size(); ++i) {
        CHECK(frames_identical(fifo_stream[i], gsp_stream[i]));
    }

    // 2. Divergent mode histories must NOT shift oracle draws for later frames.
    //    FIFO queries oracle for frame 3 (including retries); GSP skips frame 3 entirely.
    for (std::uint32_t attempt = 0; attempt < 3; ++attempt) {
        const offload::AttemptKey dropped_key{kSeed, 3, 0, attempt};
        (void)offload::DeterministicChannelOracle::is_lost(dropped_key, kLossProb);
    }

    for (std::uint64_t frame_id : {std::uint64_t{4}, std::uint64_t{17}, std::uint64_t{50}}) {
        for (std::uint32_t chunk = 0; chunk < 4; ++chunk) {
            for (std::uint32_t attempt = 0; attempt < 3; ++attempt) {
                const offload::AttemptKey key_fifo{kSeed, frame_id, chunk, attempt};
                const offload::AttemptKey key_gsp{kSeed, frame_id, chunk, attempt};
                CHECK(offload::DeterministicChannelOracle::hash_key(key_fifo) ==
                      offload::DeterministicChannelOracle::hash_key(key_gsp));
                CHECK(offload::DeterministicChannelOracle::uniform01(key_fifo) ==
                      offload::DeterministicChannelOracle::uniform01(key_gsp));
                CHECK(offload::DeterministicChannelOracle::is_lost(key_fifo, kLossProb) ==
                      offload::DeterministicChannelOracle::is_lost(key_gsp, kLossProb));
            }
        }
    }

    // 3. Domain separation: swapping frame_id/chunk_index or incrementing attempt alters hash.
    const offload::AttemptKey k_base{kSeed, 1, 2, 0};
    const offload::AttemptKey k_swap{kSeed, 2, 1, 0};
    const offload::AttemptKey k_att1{kSeed, 1, 2, 1};
    const offload::AttemptKey k_seed{kSeed + 1, 1, 2, 0};
    CHECK(offload::DeterministicChannelOracle::hash_key(k_base) !=
          offload::DeterministicChannelOracle::hash_key(k_swap));
    CHECK(offload::DeterministicChannelOracle::hash_key(k_base) !=
          offload::DeterministicChannelOracle::hash_key(k_att1));
    CHECK(offload::DeterministicChannelOracle::hash_key(k_base) !=
          offload::DeterministicChannelOracle::hash_key(k_seed));

    return EXIT_SUCCESS;
}
