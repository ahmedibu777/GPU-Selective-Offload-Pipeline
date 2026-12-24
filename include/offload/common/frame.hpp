#pragma once

#include <cstdint>
#include <vector>

#include "offload/common/types.hpp"

namespace offload {

// RAII-owned sensor frame. Payload ownership moves into Event at selection.
struct Frame {
    std::uint64_t frame_id{};
    double timestamp_s{};
    double deadline_s{};
    Imu imu{};
    Gps gps{};
    EventType event_type{EventType::Unknown};

    double rarity{};
    double uncertainty{};
    double criticality{};
    double similarity_penalty{};

    std::vector<std::uint8_t> payload;
};

// Schedulable unit. arrival_seq is assigned at queue insertion and is the
// deterministic FIFO tie-break for equal scheduling_priority.
struct Event {
    std::uint64_t event_id{};
    std::uint64_t frame_id{};
    double created_at_s{};
    double deadline_s{};

    std::uint64_t arrival_seq{};
    double value_score{};
    double scheduling_priority{};

    std::vector<std::uint8_t> payload;
};

}  // namespace offload
